// cpc_cp/src/migrate/ts_stmt.cp
// TypeScript -> CP statement lowering & TS test suite (`cap:test`) lowering pass:
// `try/catch/finally`, C-style `for (init; cond; step)` and `for (const x of iter)`,
// `switch`/`case`/`default`, braceless single/multi-line control flow wrapping,
// object method shorthand, smart semicolon insertion, and `ts_test.rs` lowering
// (`isTsTestFile`, `stripAwaitKeyword`, `rewriteTsExpectCalls`, `lowerTsTestToCapTest`).
// 100% Safe CP (Strict-RAII, zero `var`, zero `zig{}`, zero manual allocators).

import std from "std";
import { ManagedVec, OwnedBytes, ManagedStringMap, RaiiColError } from "cap:col";
import {
    TsStrList,
    QuoteState,
    isAlpha,
    isDigit,
    isIdentByte,
    isPlainIdentByte,
    trimStart,
    trimEnd,
    trimBoth,
    leadingIndent,
    trimStartStr,
    trimEndStr,
    trimEndChar,
    isAllPlainIdent,
    isValidStartIdent,
    splitLines,
    replaceAllStr,
    maskNonAsciiUtf8,
    unmaskNonAsciiUtf8,
    splitInlineComment,
    countBraces,
    countParensBrackets,
    splitTopLevel,
    splitExprTopLevel,
    findMatchingDelim,
    cpSnippetParsesOk,
} from "./ts_util.cp";
import { convertTsExpr } from "./ts_expr.cp";

pub struct SwitchState {
    pub depth: i32 = 0,
    pub pending_cases: TsStrList,
    pub in_arm: bool = false,

    pub static fn init(alloc: std.mem.Allocator, depth: i32): SwitchState {
        return SwitchState{
            depth: depth,
            pending_cases: TsStrList.init(alloc),
            in_arm: false,
        };
    }

    ~init() {
        _.pending_cases.~init();
    }
}

/// Convert `try` / `catch` / `finally` lines safely without triggering CP `E0103`.
pub fn tryConvertTryCatch(
    alloc: std.mem.Allocator,
    trimmed: []const u8,
    indent: []const u8,
    todo_count: *usize,
): RaiiColError!(OwnedBytes?) {
    if (std.mem.startsWith(u8, trimmed, "try {") && std.mem.indexOf(u8, trimmed, "catch") != null) {
        todo_count.* += 1;
        let out = OwnedBytes.init(alloc);
        out.appendFmt("{s}// TODO(cap-migrate): replace try/catch with CP ?T / ?: {s}", .{ indent, trimmed })?;
        return out;
    }
    if (std.mem.eql(u8, trimmed, "try {") || std.mem.eql(u8, trimmed, "try{")) {
        todo_count.* += 1;
        let out = OwnedBytes.init(alloc);
        out.appendFmt("{s}{{ // TODO(cap-migrate): replace try/catch with CP ?T / ?", .{indent})?;
        return out;
    }
    if (std.mem.startsWith(u8, trimmed, "} catch") || std.mem.startsWith(u8, trimmed, "catch")) {
        todo_count.* += 1;
        const prefix: []const u8 = if (trimmed[0] == '}') "} " else "";
        if (std.mem.endsWith(u8, trimmed, "{}")) {
            let out = OwnedBytes.init(alloc);
            out.appendFmt("{s}{s}// TODO(cap-migrate): replace try/catch with CP ?T / ? ({s})", .{ indent, prefix, trimmed })?;
            return out;
        }
        if (trimmed[trimmed.len - 1] == '{') {
            let var_decl = OwnedBytes.init(alloc);
            if (lp := std.mem.indexOfScalar(u8, trimmed, '(')) {
                if (rp := std.mem.indexOfScalar(u8, trimmed, ')')) {
                    if (rp > lp + 1) {
                        const raw = trimmed[lp + 1 .. rp];
                        const col = std.mem.indexOfScalar(u8, raw, ':') ?? raw.len;
                        const cname = trimBoth(raw[0..col]);
                        if (cname.len > 0 && !std.mem.eql(u8, cname, "_") && isValidStartIdent(cname)) {
                            var_decl.appendFmt("\n{s}    let {s}: string = \"\";", .{ indent, cname })?;
                        }
                    }
                }
            }
            let out = OwnedBytes.init(alloc);
            out.appendFmt("{s}{s}{{ // TODO(cap-migrate): replace try/catch with CP ?T / ? ({s}){s}", .{ indent, prefix, trimmed, var_decl.asSlice() })?;
            return out;
        }
        let out = OwnedBytes.init(alloc);
        out.appendFmt("{s}{s}// TODO(cap-migrate): replace try/catch with CP ?T / ? ({s})", .{ indent, prefix, trimmed })?;
        return out;
    }
    if (std.mem.startsWith(u8, trimmed, "} finally") || std.mem.startsWith(u8, trimmed, "finally")) {
        todo_count.* += 1;
        const prefix: []const u8 = if (trimmed[0] == '}') "} " else "";
        if (trimmed[trimmed.len - 1] == '{') {
            let out = OwnedBytes.init(alloc);
            out.appendFmt("{s}{s}{{ // TODO(cap-migrate): replace finally with CP defer", .{ indent, prefix })?;
            return out;
        }
    }
    return null;
}

/// Convert `for (const x of arr)` -> `for (x of arr)` and `for (const k in obj)` -> `for (k of obj)`.
pub fn tryConvertForOfLoop(
    alloc: std.mem.Allocator,
    trimmed: []const u8,
    indent: []const u8,
    todo_count: *usize,
): RaiiColError!(OwnedBytes?) {
    if (!std.mem.startsWith(u8, trimmed, "for")) return null;
    const after_for = trimStart(trimmed[3..]);
    if (after_for.len == 0 || after_for[0] != '(') return null;
    const rp_opt = findMatchingDelim(after_for, 0, '(', ')');
    if (rp_opt == null) return null;
    const rp = rp_opt.?;
    const header = trimBoth(after_for[1..rp]);
    const tail = trimBoth(after_for[rp + 1 ..]);

    let sep_pos: usize? = std.mem.indexOf(u8, header, " of ");
    let is_in = false;
    if (sep_pos == null) {
        sep_pos = std.mem.indexOf(u8, header, " in ");
        is_in = sep_pos != null;
    }
    if (sep := sep_pos) {
        let lhs = trimBoth(header[0..sep]);
        lhs = trimBoth(trimStartStr(lhs, "const "));
        lhs = trimBoth(trimStartStr(lhs, "let "));
        lhs = trimBoth(trimStartStr(lhs, "var "));
        const rhs_raw = trimBoth(header[sep + 4 ..]);
        const rhs = convertTsExpr(alloc, rhs_raw, todo_count)?;
        let out = OwnedBytes.init(alloc);
        const conv_tail = if (tail.len > 0) convertTsExpr(alloc, tail, todo_count)? else OwnedBytes.init(alloc);
        if (conv_tail.isEmpty()) {
            out.appendFmt("{s}for ({s} of {s})", .{ indent, lhs, rhs.asSlice() })?;
        } else {
            out.appendFmt("{s}for ({s} of {s}) {s}", .{ indent, lhs, rhs.asSlice(), conv_tail.asSlice() })?;
        }
        if (is_in) {
            todo_count.* += 1;
            out.appendSlice(" // [cap-migrate] for..in -> for..of")?;
        }
        return out;
    }
    return null;
}

/// Convert C-style `for (init; cond; step) ...` into CP `init; while (cond) ...`.
pub fn tryConvertCForLoop(
    alloc: std.mem.Allocator,
    trimmed: []const u8,
    indent: []const u8,
    todo_count: *usize,
): RaiiColError!(OwnedBytes?) {
    if (!std.mem.startsWith(u8, trimmed, "for")) return null;
    const rest = trimStart(trimmed[3..]);
    if (rest.len == 0 || rest[0] != '(') return null;
    const rp_opt = findMatchingDelim(rest, 0, '(', ')');
    if (rp_opt == null) return null;
    const rp = rp_opt.?;
    const parts = splitExprTopLevel(alloc, rest[1..rp], ';')?;
    if (parts.count() != 3) return null;

    const init_conv = convertTsExpr(alloc, trimBoth(parts.get(0)), todo_count)?;
    const init_clean = trimEndChar(init_conv.asSlice(), ';');
    let cond = OwnedBytes.init(alloc);
    if (trimBoth(parts.get(1)).len == 0) {
        cond.appendSlice("true")?;
    } else {
        const c = convertTsExpr(alloc, trimBoth(parts.get(1)), todo_count)?;
        cond.appendSlice(c.asSlice())?;
    }
    const step = convertTsExpr(alloc, trimBoth(parts.get(2)), todo_count)?;
    const tail = trimBoth(rest[rp + 1 ..]);

    let out = OwnedBytes.init(alloc);
    if (tail.len == 0 || std.mem.eql(u8, tail, "{")) {
        if (init_clean.len > 0) {
            out.appendFmt("{s}{s};\n", .{ indent, init_clean })?;
        }
        const brace: []const u8 = if (std.mem.eql(u8, tail, "{")) " {" else "";
        out.appendFmt("{s}while ({s}){s} // [cap-migrate] for-step: {s}", .{ indent, cond.asSlice(), brace, step.asSlice() })?;
        return out;
    }

    const conv_tail = convertTsExpr(alloc, trimEndChar(tail, ';'), todo_count)?;
    const ct = conv_tail.asSlice();
    if (ct.len > 0 && ct[0] == '{') {
        if (init_clean.len == 0) {
            out.appendFmt("{s}while ({s}) {s} // [cap-migrate] for-step: {s}", .{ indent, cond.asSlice(), ct, step.asSlice() })?;
        } else {
            out.appendFmt("{s}{{ {s}; while ({s}) {s} }} // [cap-migrate] for-step: {s}", .{ indent, init_clean, cond.asSlice(), ct, step.asSlice() })?;
        }
    } else if (init_clean.len == 0) {
        out.appendFmt("{s}while ({s}) {{ {s}; {s}; }}", .{ indent, cond.asSlice(), ct, step.asSlice() })?;
    } else {
        out.appendFmt("{s}{{ {s}; while ({s}) {{ {s}; {s}; }} }}", .{ indent, init_clean, cond.asSlice(), ct, step.asSlice() })?;
    }
    return out;
}

fn tryWrapTail(
    alloc: std.mem.Allocator,
    indent: []const u8,
    head: []const u8,
    tail: []const u8,
    comment: []const u8,
): RaiiColError!(OwnedBytes?) {
    const t = trimBoth(tail);
    if (t.len == 0
        || t[0] == '{'
        || std.mem.startsWith(u8, t, "if ")
        || std.mem.startsWith(u8, t, "if(")
        || std.mem.indexOf(u8, t, " else ") != null)
    {
        return null;
    }
    let out = OwnedBytes.init(alloc);
    const need_semi = t[t.len - 1] != ';' && t[t.len - 1] != '}';
    const semi: []const u8 = if (need_semi) ";" else "";
    if (comment.len == 0) {
        out.appendFmt("{s}{s} {{ {s}{s} }}", .{ indent, head, t, semi })?;
    } else {
        out.appendFmt("{s}{s} {{ {s}{s} }} {s}", .{ indent, head, t, semi, comment })?;
    }
    return out;
}

/// Wrap single-line braceless `if (cond) stmt` / `else if (cond) stmt` / `else stmt`.
pub fn wrapSingleLineControlFlow(alloc: std.mem.Allocator, line: []const u8): RaiiColError!OwnedBytes {
    const sp = splitInlineComment(line);
    const trimmed = trimBoth(sp.code);
    const indent = leadingIndent(sp.code);

    if (std.mem.startsWith(u8, trimmed, "if ") || std.mem.startsWith(u8, trimmed, "if(")) {
        if (lp := std.mem.indexOfScalar(u8, trimmed, '(')) {
            if (rp := findMatchingDelim(trimmed, lp, '(', ')')) {
                if (res := tryWrapTail(alloc, indent, trimmed[0 .. rp + 1], trimmed[rp + 1 ..], sp.comment)?) {
                    return res;
                }
            }
        }
    } else if (std.mem.startsWith(u8, trimmed, "else ")) {
        const ae = trimStart(trimmed[5..]);
        if (std.mem.startsWith(u8, ae, "if ") || std.mem.startsWith(u8, ae, "if(")) {
            if (lp := std.mem.indexOfScalar(u8, trimmed, '(')) {
                if (rp := findMatchingDelim(trimmed, lp, '(', ')')) {
                    if (res := tryWrapTail(alloc, indent, trimmed[0 .. rp + 1], trimmed[rp + 1 ..], sp.comment)?) {
                        return res;
                    }
                }
            }
        } else if (res := tryWrapTail(alloc, indent, "else", ae, sp.comment)?) {
            return res;
        }
    } else if (std.mem.startsWith(u8, trimmed, "} else ")) {
        const ae = trimStart(trimmed[7..]);
        if (std.mem.startsWith(u8, ae, "if ") || std.mem.startsWith(u8, ae, "if(")) {
            if (lp := std.mem.indexOfScalar(u8, trimmed, '(')) {
                if (rp := findMatchingDelim(trimmed, lp, '(', ')')) {
                    if (res := tryWrapTail(alloc, indent, trimmed[0 .. rp + 1], trimmed[rp + 1 ..], sp.comment)?) {
                        return res;
                    }
                }
            }
        } else if (res := tryWrapTail(alloc, indent, "} else", ae, sp.comment)?) {
            return res;
        }
    }
    return OwnedBytes.fromSlice(alloc, line);
}

struct PendingClose {
    pub indent: []const u8,
    pub target_depth: i32 = 0,
    pub waiting_for_body: bool = true,
    pub is_if_stmt: bool = false,
}

fn peekNextCtrlKind(lines: []const []const u8, start: usize): u8 {
    let idx = start;
    while (idx < lines.len) : (idx += 1) {
        const sp = splitInlineComment(lines[idx]);
        const t = trimBoth(sp.code);
        if (t.len > 0) {
            if (t[0] == '{') return 1; // "{"
            if (std.mem.eql(u8, t, "else")
                || std.mem.startsWith(u8, t, "else ")
                || std.mem.startsWith(u8, t, "else(")
                || std.mem.startsWith(u8, t, "else{"))
            {
                return 2; // "else"
            }
            return 3; // "other"
        }
    }
    return 0;
}

/// Wrap multi-line braceless control-flow statements in `{ ... }`.
pub fn wrapMultilineBracelessControlFlow(alloc: std.mem.Allocator, code: []const u8): RaiiColError!OwnedBytes {
    const lines_vec = splitLines(alloc, code)?;
    const lines = lines_vec.asSlice();
    let out = OwnedBytes.init(alloc);
    out.reserve(code.len + 256)?;
    let pending = ManagedVec<PendingClose>.init(alloc);
    let brace_depth: i32 = 0;
    let paren_depth: i32 = 0;
    let bracket_depth: i32 = 0;
    let paren_opened_ctrl = false;

    let i: usize = 0;
    while (i < lines.len) : (i += 1) {
        const line = lines[i];
        const sp = splitInlineComment(line);
        const trimmed = trimBoth(sp.code);
        const indent = leadingIndent(sp.code);
        const is_code_line = trimmed.len > 0;

        if (is_code_line) {
            let pi: usize = 0;
            while (pi < pending.length()) : (pi += 1) {
                pending.items[pi].waiting_for_body = false;
            }
        }

        const prev_paren = paren_depth;
        const pb = countParensBrackets(sp.code);
        paren_depth = if (paren_depth + pb.parens > 0) (paren_depth + pb.parens) else 0;
        bracket_depth = if (bracket_depth + pb.brackets > 0) (bracket_depth + pb.brackets) else 0;
        const bc = countBraces(sp.code);
        brace_depth += bc.opens - bc.closes;

        const starts_if = std.mem.startsWith(u8, trimmed, "if ")
            || std.mem.startsWith(u8, trimmed, "if(")
            || std.mem.startsWith(u8, trimmed, "else if ")
            || std.mem.startsWith(u8, trimmed, "else if(")
            || std.mem.startsWith(u8, trimmed, "} else if ")
            || std.mem.startsWith(u8, trimmed, "} else if(");
        const starts_loop = std.mem.startsWith(u8, trimmed, "while ")
            || std.mem.startsWith(u8, trimmed, "while(")
            || std.mem.startsWith(u8, trimmed, "for ")
            || std.mem.startsWith(u8, trimmed, "for(");

        if (prev_paren == 0 && paren_depth > 0) {
            paren_opened_ctrl = starts_if || starts_loop;
        }

        const next_kind = peekNextCtrlKind(lines, i + 1);
        const ends_rp = trimmed.len > 0 && trimmed[trimmed.len - 1] == ')';
        const is_single_header_if = starts_if && ends_rp && paren_depth == 0;
        const is_single_header_loop = starts_loop && ends_rp && paren_depth == 0;
        const is_ml_close = prev_paren > 0 && paren_depth == 0 && paren_opened_ctrl && std.mem.eql(u8, trimmed, ")");
        const is_bare_else = std.mem.eql(u8, trimmed, "else") || std.mem.eql(u8, trimmed, "} else");

        if (paren_depth == 0) paren_opened_ctrl = false;

        if ((is_single_header_if || is_single_header_loop || is_ml_close || is_bare_else)
            && next_kind != 0 && next_kind != 1)
        {
            if (sp.comment.len == 0) {
                out.appendFmt("{s} {{\n", .{trimEnd(sp.code)})?;
            } else {
                out.appendFmt("{s} {{ {s}\n", .{ trimEnd(sp.code), sp.comment })?;
            }
            brace_depth += 1;
            pending.push(PendingClose{
                indent: indent,
                target_depth: brace_depth,
                waiting_for_body: true,
                is_if_stmt: is_single_header_if || is_ml_close,
            })?;
            continue;
        }

        out.appendSlice(line)?;
        out.appendByte('\n')?;

        if (is_code_line) {
            while (pending.length() > 0) {
                const top = pending.items[pending.length() - 1];
                if (!top.waiting_for_body && brace_depth == top.target_depth && paren_depth == 0 && bracket_depth == 0) {
                    const popped = pending.pop().?;
                    out.appendFmt("{s}}}\n", .{popped.indent})?;
                    brace_depth -= 1;
                    if (popped.is_if_stmt && next_kind == 2) break;
                } else {
                    break;
                }
            }
        }
    }

    while (pending.length() > 0) {
        const popped = pending.pop().?;
        out.appendFmt("{s}}}\n", .{popped.indent})?;
    }
    if ((code.len == 0 || code[code.len - 1] != '\n') && out.length() > 0 && out.asSlice()[out.length() - 1] == '\n') {
        out.truncate(out.length() - 1);
    }
    return out;
}

/// Convert JS object literal method shorthand `foo(a, b) {` -> `foo: (a, b) => {`.
pub fn tryConvertObjectMethodShorthand(
    alloc: std.mem.Allocator,
    trimmed: []const u8,
    indent: []const u8,
    todo_count: *usize,
): RaiiColError!(OwnedBytes?) {
    let rest = trimmed;
    let is_async = false;
    if (std.mem.startsWith(u8, rest, "async ")) {
        is_async = true;
        rest = trimBoth(rest[6..]);
    }
    let name_end: usize = 0;
    while (name_end < rest.len && isPlainIdentByte(rest[name_end])) : (name_end += 1) {}
    if (name_end == 0) return null;
    const mname = rest[0..name_end];
    const skip_kws: [13][]const u8 = .{ "if", "for", "while", "switch", "catch", "function", "return", "const", "let", "var", "else", "fn", "pub" };
    let ki: usize = 0;
    while (ki < skip_kws.len) : (ki += 1) {
        if (std.mem.eql(u8, mname, skip_kws[ki])) return null;
    }
    const after_name = trimBoth(rest[name_end..]);
    if (after_name.len == 0 || after_name[0] != '(') return null;
    const rp_opt = findMatchingDelim(after_name, 0, '(', ')');
    if (rp_opt == null) return null;
    const rp = rp_opt.?;
    const after_params = trimBoth(after_name[rp + 1 ..]);
    const lb_opt = std.mem.indexOfScalar(u8, after_params, '{');
    if (lb_opt == null) return null;
    const lbrace = lb_opt.?;

    const parts = splitTopLevel(alloc, after_name[1..rp], ',')?;
    let clean_params = TsStrList.init(alloc);
    let pi: usize = 0;
    while (pi < parts.count()) : (pi += 1) {
        let pt = trimBoth(parts.get(pi));
        if (pt.len == 0) continue;
        pt = trimBoth(trimStartStr(pt, "..."));
        if (pt.len > 0 && (pt[0] == '{' || pt[0] == '[')) {
            let pname = OwnedBytes.init(alloc);
            if (pi == 0) pname.appendSlice("_p")?;
            else pname.appendFmt("_p{d}", .{pi})?;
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
    const conv_tail = convertTsExpr(alloc, after_params[lbrace..], todo_count)?;
    const async_kw: []const u8 = if (is_async) "async " else "";
    let out = OwnedBytes.init(alloc);
    out.appendFmt("{s}{s}: {s}({s}) => {s}", .{ indent, mname, async_kw, joined.asSlice(), conv_tail.asSlice() })?;
    return out;
}

pub fn peekNextCodeLine(lines: []const []const u8, start: usize): []const u8 {
    let idx = start;
    while (idx < lines.len) : (idx += 1) {
        const t = trimBoth(lines[idx]);
        if (t.len > 0
            && !std.mem.startsWith(u8, t, "//")
            && !std.mem.startsWith(u8, t, "/*")
            && t[0] != '*')
        {
            return t;
        }
    }
    return "";
}

/// Append `;` when needed by CP parser, avoiding multi-line continuations and object literals.
pub fn maybeAppendSemicolon(
    alloc: std.mem.Allocator,
    line: []const u8,
    paren_depth: i32,
    bracket_depth: i32,
    next_code_line: []const u8,
): RaiiColError!OwnedBytes {
    if (paren_depth > 0 || bracket_depth > 0) return OwnedBytes.fromSlice(alloc, line);
    const sp = splitInlineComment(line);
    const trimmed = trimEnd(sp.code);
    if (trimmed.len == 0) return OwnedBytes.fromSlice(alloc, line);
    const last = trimmed[trimmed.len - 1];
    if (last == ';' || last == '{' || last == '}' || last == ',' || last == ':' || last == '('
        || last == '[' || last == '\\' || last == '+' || last == '-' || last == '*' || last == '/'
        || last == '?' || last == '&' || last == '|' || last == '=' || last == '<' || last == '>' || last == '.')
    {
        return OwnedBytes.fromSlice(alloc, line);
    }
    if (next_code_line.len > 0) {
        const nc = next_code_line[0];
        if (nc == '.' || nc == '?' || nc == ':' || nc == '+' || nc == '-' || nc == '*'
            || nc == '/' || nc == ')' || nc == ']' || nc == ','
            || std.mem.startsWith(u8, next_code_line, "&&")
            || std.mem.startsWith(u8, next_code_line, "||"))
        {
            return OwnedBytes.fromSlice(alloc, line);
        }
    }
    const t = trimStart(trimmed);
    const skip_prefixes: [20][]const u8 = .{
        "if ", "if(", "else", "for ", "for(", "while ", "while(", "switch ",
        "case ", "default:", "pub ", "fn ", "async ", "struct ", "class ",
        "enum ", "//", "/*", "*", "...",
    };
    let pi: usize = 0;
    while (pi < skip_prefixes.len) : (pi += 1) {
        if (std.mem.startsWith(u8, t, skip_prefixes[pi])) return OwnedBytes.fromSlice(alloc, line);
    }
    if (std.mem.endsWith(u8, t, " else") || std.mem.eql(u8, t, "} else")) {
        return OwnedBytes.fromSlice(alloc, line);
    }
    if (std.mem.startsWith(u8, next_code_line, "}")) {
        const is_stmt_kw = std.mem.startsWith(u8, t, "return")
            || std.mem.startsWith(u8, t, "let ")
            || std.mem.startsWith(u8, t, "const ")
            || std.mem.startsWith(u8, t, "break")
            || std.mem.startsWith(u8, t, "continue")
            || std.mem.startsWith(u8, t, "defer ");
        if (!is_stmt_kw) {
            if (isAllPlainIdent(t)) return OwnedBytes.fromSlice(alloc, line);
            if (colon := std.mem.indexOfScalar(u8, t, ':')) {
                const k = trimBoth(t[0..colon]);
                if (k.len > 0 && (isAllPlainIdent(k) || (k.len >= 2 && k[0] == '"' && k[k.len - 1] == '"'))) {
                    return OwnedBytes.fromSlice(alloc, line);
                }
            }
        }
    }
    let out = OwnedBytes.init(alloc);
    if (sp.comment.len == 0) out.appendFmt("{s};", .{trimmed})?;
    else out.appendFmt("{s}; {s}", .{ trimmed, sp.comment })?;
    return out;
}

// ============================================================================
// TypeScript Test Suite -> CP `cap:test` Lowering Pass (1:1 `ts_test.rs`)
// ============================================================================

pub fn isTsTestFile(rel_path: []const u8, source: []const u8): bool {
    const suffixes: [8][]const u8 = .{
        ".test.ts", ".spec.ts", ".test.tsx", ".spec.tsx",
        ".test.mts", ".spec.mts", ".test.js", ".spec.js",
    };
    let si: usize = 0;
    while (si < suffixes.len) : (si += 1) {
        if (std.mem.endsWith(u8, rel_path, suffixes[si])) return true;
    }
    if (std.mem.indexOf(u8, rel_path, "__tests__/") != null) return true;
    const pats: [11][]const u8 = .{
        "\"cap:test\"", "'cap:test'", "\"bun:test\"", "'bun:test'",
        "\"@playwright/test\"", "'@playwright/test'", "\"vitest\"", "'vitest'",
        "\"node:test\"", "'node:test'", "test as it",
    };
    let pi: usize = 0;
    while (pi < pats.len) : (pi += 1) {
        if (std.mem.indexOf(u8, source, pats[pi]) != null) return true;
    }
    return false;
}

fn isTestFrameworkImportLine(trimmed: []const u8): bool {
    if (!std.mem.startsWith(u8, trimmed, "import ")) return false;
    const targets: [10][]const u8 = .{
        "from \"cap:test\"", "from 'cap:test'", "from \"bun:test\"", "from 'bun:test'",
        "from \"@playwright/test\"", "from '@playwright/test'", "from \"vitest\"", "from 'vitest'",
        "from \"node:test\"", "from 'node:test'",
    };
    let i: usize = 0;
    while (i < targets.len) : (i += 1) {
        if (std.mem.indexOf(u8, trimmed, targets[i]) != null) return true;
    }
    return false;
}

/// Remove standalone `await ` keywords outside string literals and `//` comments.
pub fn stripAwaitKeyword(alloc: std.mem.Allocator, line: []const u8): RaiiColError!OwnedBytes {
    if (std.mem.indexOf(u8, line, "await") == null) return OwnedBytes.fromSlice(alloc, line);
    let out = OwnedBytes.init(alloc);
    out.reserve(line.len)?;
    let qs = QuoteState{};
    let i: usize = 0;

    while (i < line.len) {
        if (next_i := qs.stepCopy(line, i, &out)?) { i = next_i; continue; }
        if (i + 5 <= line.len && std.mem.eql(u8, line[i .. i + 5], "await")) {
            const prev_ok = i == 0 || !isIdentByte(line[i - 1]);
            const next_ok = i + 5 < line.len && (line[i + 5] == ' ' || line[i + 5] == '\t' || line[i + 5] == '(');
            if (prev_ok && next_ok) {
                i += 5;
                while (i < line.len && (line[i] == ' ' || line[i] == '\t')) : (i += 1) {}
                continue;
            }
        }
        out.appendByte(line[i])?;
        i += 1;
    }
    return out;
}

/// Strip `async ` before arrow callbacks `async (...) =>` outside strings/comments.
pub fn stripAsyncArrows(alloc: std.mem.Allocator, line: []const u8): RaiiColError!OwnedBytes {
    if (std.mem.indexOf(u8, line, "async") == null) return OwnedBytes.fromSlice(alloc, line);
    let out = OwnedBytes.init(alloc);
    out.reserve(line.len)?;
    let qs = QuoteState{};
    let i: usize = 0;

    while (i < line.len) {
        if (next_i := qs.stepCopy(line, i, &out)?) { i = next_i; continue; }
        if (i + 5 <= line.len && std.mem.eql(u8, line[i .. i + 5], "async")) {
            const prev_ok = i == 0 || !isIdentByte(line[i - 1]);
            const rest = line[i + 5 ..];
            const trimmed_rest = trimStart(rest);
            if (prev_ok && trimmed_rest.len > 0 && trimmed_rest[0] == '(' && std.mem.indexOf(u8, rest, "=>") != null) {
                i += 5;
                while (i < line.len && (line[i] == ' ' || line[i] == '\t')) : (i += 1) {}
                continue;
            }
        }
        out.appendByte(line[i])?;
        i += 1;
    }
    return out;
}

/// Normalize `test("name", async ({ page }) => {` / `it(...)` to `test("name", () => {`.
pub fn normalizeTestCallLine(alloc: std.mem.Allocator, line: []const u8): RaiiColError!OwnedBytes {
    const indent = leadingIndent(line);
    const trimmed = trimBoth(line);

    const mod_calls: [10][]const u8 = .{
        "it.fail(", "it.fixme(", "it.slow(", "it.setTimeout(", "it.use(",
        "test.fail(", "test.fixme(", "test.slow(", "test.setTimeout(", "test.use(",
    };
    let mi: usize = 0;
    while (mi < mod_calls.len) : (mi += 1) {
        if (std.mem.startsWith(u8, trimmed, mod_calls[mi])) {
            let out = OwnedBytes.init(alloc);
            out.appendFmt("{s}// [cap-migrate] {s}", .{ indent, trimmed })?;
            return out;
        }
    }

    let args_rest: []const u8 = "";
    let matched = false;
    const callees: [6][]const u8 = .{ "test(", "it(", "test.only(", "test.skip(", "it.only(", "it.skip(" };
    let ci: usize = 0;
    while (ci < callees.len) : (ci += 1) {
        if (std.mem.startsWith(u8, trimmed, callees[ci])) {
            args_rest = trimmed[callees[ci].len..];
            matched = true;
            break;
        }
    }
    if (!matched) return OwnedBytes.fromSlice(alloc, line);

    let qs = QuoteState{};
    let dp: i32 = 0;
    let comma_idx: usize? = null;
    let i: usize = 0;
    while (i < args_rest.len) {
        if (next_i := qs.stepSkip(args_rest, i)) { i = next_i; continue; }
        const b = args_rest[i];
        if (b == '(') dp += 1;
        else if (b == ')') dp -= 1;
        else if (b == ',' && dp == 0) { comma_idx = i; break; }
        i += 1;
    }
    if (comma_idx == null) {
        let out = OwnedBytes.init(alloc);
        out.appendFmt("{s}test({s}", .{ indent, args_rest })?;
        return out;
    }
    const cidx = comma_idx.?;
    const name_arg = trimBoth(args_rest[0..cidx]);
    let cb = trimStart(args_rest[cidx + 1 ..]);
    if (cb.len > 0 && cb[0] == '{') {
        if (close_b := findMatchingDelim(cb, 0, '{', '}')) {
            const after_opts = trimStart(cb[close_b + 1 ..]);
            if (after_opts.len > 0 && after_opts[0] == ',') cb = trimStart(after_opts[1..]);
        }
    }
    if (std.mem.startsWith(u8, cb, "async ")) cb = trimStart(cb[6..]);

    if (cb.len > 0 && cb[0] == '(') {
        if (close_p := findMatchingDelim(cb, 0, '(', ')')) {
            const after_p = trimStart(cb[close_p + 1 ..]);
            if (std.mem.startsWith(u8, after_p, "=>")) {
                const after_arrow = after_p[2..];
                let out = OwnedBytes.init(alloc);
                out.appendFmt("{s}test({s}, () =>{s}", .{ indent, name_arg, after_arrow })?;
                return out;
            }
        }
    }
    let out = OwnedBytes.init(alloc);
    out.appendFmt("{s}test({s}, {s}", .{ indent, name_arg, cb })?;
    return out;
}

/// Lower `expect(a).<matcher>(b)`, `expect.poll(() => a).<matcher>(b)`, `expect.soft(a).<matcher>(b)`.
pub fn rewriteTsExpectCalls(alloc: std.mem.Allocator, line: []const u8): RaiiColError!OwnedBytes {
    if (std.mem.indexOf(u8, line, "expect(") == null
        && std.mem.indexOf(u8, line, "expect.poll(") == null
        && std.mem.indexOf(u8, line, "expect.soft(") == null)
    {
        return OwnedBytes.fromSlice(alloc, line);
    }
    const sp = splitInlineComment(line);
    const code = sp.code;
    let out = OwnedBytes.init(alloc);
    out.reserve(code.len + 32)?;
    let qs = QuoteState{};
    let i: usize = 0;

    while (i < code.len) {
        if (next_i := qs.stepCopy(code, i, &out)?) { i = next_i; continue; }
        let plen: usize = 0;
        if (std.mem.startsWith(u8, code[i..], "expect.poll(") || std.mem.startsWith(u8, code[i..], "expect.soft(")) {
            plen = 12;
        } else if (std.mem.startsWith(u8, code[i..], "expect(")) {
            plen = 7;
        }
        if (plen > 0 && (i == 0 || !isIdentByte(code[i - 1]))) {
            if (close_exp := findMatchingDelim(code, i + plen - 1, '(', ')')) {
                const args_list = splitExprTopLevel(alloc, trimBoth(code[i + plen .. close_exp]), ',')?;
                let raw_actual: []const u8 = if (args_list.count() > 0) args_list.get(0) else "";
                if (plen == 12) {
                    const u1 = trimStartStr(raw_actual, "() =>");
                    const u2 = trimStartStr(u1, "()=>");
                    const ut = trimBoth(u2);
                    if (ut.len > 0 && ut[0] != '{') raw_actual = ut;
                }
                let pos = close_exp + 1;
                while (pos < code.len && (code[pos] == ' ' || code[pos] == '\t')) : (pos += 1) {}
                if (pos < code.len && code[pos] == '.') {
                    pos += 1;
                    let negated = false;
                    if (std.mem.startsWith(u8, code[pos..], "not.")) {
                        negated = true;
                        pos += 4;
                    }
                    const m_start = pos;
                    while (pos < code.len && isPlainIdentByte(code[pos])) : (pos += 1) {}
                    const matcher = code[m_start..pos];
                    if (pos < code.len && code[pos] == '(') {
                        if (close_m := findMatchingDelim(code, pos, '(', ')')) {
                            const expected = trimBoth(code[pos + 1 .. close_m]);
                            let lowered = OwnedBytes.init(alloc);
                            let ok = true;
                            if (std.mem.eql(u8, matcher, "toBe") || std.mem.eql(u8, matcher, "toEqual") || std.mem.eql(u8, matcher, "toStrictEqual")) {
                                if (negated) lowered.appendFmt("expect_eq({s} != {s}, true)", .{ raw_actual, expected })?;
                                else lowered.appendFmt("expect_eq({s}, {s})", .{ raw_actual, expected })?;
                            } else if (std.mem.eql(u8, matcher, "toBeTruthy")) {
                                lowered.appendFmt("expect_eq({s}, {s})", .{ raw_actual, if (negated) "false" else "true" })?;
                            } else if (std.mem.eql(u8, matcher, "toBeFalsy")) {
                                lowered.appendFmt("expect_eq({s}, {s})", .{ raw_actual, if (negated) "true" else "false" })?;
                            } else if (std.mem.eql(u8, matcher, "toBeNull") || std.mem.eql(u8, matcher, "toBeUndefined")) {
                                lowered.appendFmt("expect_eq({s} {s} null, true)", .{ raw_actual, if (negated) "!=" else "==" })?;
                            } else if (std.mem.eql(u8, matcher, "toBeDefined")) {
                                lowered.appendFmt("expect_eq({s} {s} null, true)", .{ raw_actual, if (negated) "==" else "!=" })?;
                            } else if (std.mem.eql(u8, matcher, "toContain")) {
                                lowered.appendFmt("expect_eq(std.mem.indexOf(u8, {s}, {s}) {s} null, true)", .{ raw_actual, expected, if (negated) "==" else "!=" })?;
                            } else if (std.mem.eql(u8, matcher, "toBeGreaterThan")) {
                                lowered.appendFmt("expect_eq({s} {s} {s}, true)", .{ raw_actual, if (negated) "<=" else ">", expected })?;
                            } else if (std.mem.eql(u8, matcher, "toBeGreaterThanOrEqual")) {
                                lowered.appendFmt("expect_eq({s} {s} {s}, true)", .{ raw_actual, if (negated) "<" else ">=", expected })?;
                            } else if (std.mem.eql(u8, matcher, "toBeLessThan")) {
                                lowered.appendFmt("expect_eq({s} {s} {s}, true)", .{ raw_actual, if (negated) ">=" else "<", expected })?;
                            } else if (std.mem.eql(u8, matcher, "toBeLessThanOrEqual")) {
                                lowered.appendFmt("expect_eq({s} {s} {s}, true)", .{ raw_actual, if (negated) ">" else "<=", expected })?;
                            } else if (std.mem.eql(u8, matcher, "toHaveLength") || std.mem.eql(u8, matcher, "toHaveCount")) {
                                lowered.appendFmt("expect_eq(({s}).len {s} {s}, true)", .{ raw_actual, if (negated) "!=" else "==", expected })?;
                            } else {
                                ok = false;
                            }
                            if (ok) {
                                out.appendSlice(lowered.asSlice())?;
                                i = close_m + 1;
                                continue;
                            }
                        }
                    }
                }
            }
        }
        out.appendByte(code[i])?;
        i += 1;
    }
    out.appendSlice(sp.comment)?;
    return out;
}

fn isDescribeOpenLine(trimmed: []const u8): bool {
    const s = trimStart(trimStartStr(trimmed, "await "));
    const starts = std.mem.startsWith(u8, s, "describe(")
        || std.mem.startsWith(u8, s, "test.describe(")
        || std.mem.startsWith(u8, s, "describe.only(")
        || std.mem.startsWith(u8, s, "describe.skip(")
        || std.mem.startsWith(u8, s, "test.step(");
    if (!starts) return false;
    const bc = countBraces(trimmed);
    return bc.opens > bc.closes;
}

fn isDescribeCloseLine(trimmed: []const u8): bool {
    const sp = splitInlineComment(trimmed);
    const c = trimBoth(sp.code);
    return std.mem.eql(u8, c, "});") || std.mem.eql(u8, c, "})");
}

fn wrapTopLevelTestsInMain(alloc: std.mem.Allocator, code: []const u8): RaiiColError!OwnedBytes {
    if (std.mem.indexOf(u8, code, "fn main(") != null || std.mem.indexOf(u8, code, "fn main (") != null) {
        return OwnedBytes.fromSlice(alloc, code);
    }
    const lines = splitLines(alloc, code)?;
    let outer = TsStrList.init(alloc);
    let main_lines = TsStrList.init(alloc);
    let brace_depth: i32 = 0;
    let in_test_block = false;
    let test_base_indent: usize = 0;

    let i: usize = 0;
    while (i < lines.length()) : (i += 1) {
        const raw = lines.items[i];
        const trimmed = trimBoth(raw);

        if (!in_test_block && brace_depth == 0 && std.mem.startsWith(u8, trimmed, "test(")) {
            in_test_block = true;
            test_base_indent = leadingIndent(raw).len;
            const stripped = if (test_base_indent <= raw.len) raw[test_base_indent..] else trimmed;
            const bc = countBraces(stripped);
            brace_depth += bc.opens - bc.closes;
            let ml = OwnedBytes.init(alloc);
            ml.appendFmt("    {s}", .{stripped})?;
            if (brace_depth <= 0) {
                brace_depth = 0;
                const ts = trimEnd(stripped);
                if (ts.len > 0 && ts[ts.len - 1] == ')') ml.appendByte(';')?;
                in_test_block = false;
            }
            main_lines.push(ml.asSlice())?;
            continue;
        }
        if (in_test_block) {
            const bc = countBraces(raw);
            brace_depth += bc.opens - bc.closes;
            const stripped = if (test_base_indent <= raw.len && leadingIndent(raw).len >= test_base_indent) raw[test_base_indent..] else raw;
            if (brace_depth <= 0) {
                brace_depth = 0;
                in_test_block = false;
                let ml = OwnedBytes.init(alloc);
                const sp = splitInlineComment(stripped);
                if (std.mem.endsWith(u8, trimEnd(sp.code), "})")) {
                    ml.appendFmt("    {s};", .{trimEnd(stripped)})?;
                } else {
                    ml.appendFmt("    {s}", .{stripped})?;
                }
                main_lines.push(ml.asSlice())?;
            } else if (trimBoth(stripped).len == 0) {
                main_lines.push("")?;
            } else {
                let ml = OwnedBytes.init(alloc);
                ml.appendFmt("    {s}", .{stripped})?;
                main_lines.push(ml.asSlice())?;
            }
            continue;
        }
        const bc = countBraces(raw);
        brace_depth = if (brace_depth + bc.opens - bc.closes > 0) (brace_depth + bc.opens - bc.closes) else 0;
        outer.push(raw)?;
    }

    if (main_lines.isEmpty()) return OwnedBytes.fromSlice(alloc, code);
    let result = outer.join(alloc, "\n")?;
    if (result.length() == 0 || result.asSlice()[result.length() - 1] != '\n') result.appendByte('\n')?;
    result.appendSlice("\nfn main() {\n")?;
    let mi: usize = 0;
    while (mi < main_lines.count()) : (mi += 1) {
        result.appendSlice(main_lines.get(mi))?;
        result.appendByte('\n')?;
    }
    result.appendSlice("}\n")?;
    return result;
}

/// Full TS test lowering pipeline applied to transpiled CP output.
pub fn lowerTsTestToCapTest(alloc: std.mem.Allocator, cp_code: []const u8): RaiiColError!OwnedBytes {
    const mr = maskNonAsciiUtf8(alloc, cp_code)?;
    const raw_lines = splitLines(alloc, mr.masked.asSlice())?;
    let out_lines = TsStrList.init(alloc);
    let emitted_import = false;
    let brace_depth: i32 = 0;
    let describe_depths = ManagedVec<i32>.init(alloc);

    let li: usize = 0;
    while (li < raw_lines.length()) {
        const raw_line = raw_lines.items[li];
        li += 1;
        const trimmed = trimBoth(raw_line);
        const indent = leadingIndent(raw_line);

        if (brace_depth == 0 && isTestFrameworkImportLine(trimmed)) {
            if (!emitted_import) {
                out_lines.push("import { test, expect_eq } from \"cap:test\";")?;
                emitted_import = true;
            }
            continue;
        }
        if (isDescribeOpenLine(trimmed)) {
            describe_depths.push(brace_depth)?;
            let comment = OwnedBytes.init(alloc);
            comment.appendFmt("{s}// [cap-test] {s}", .{ indent, trimmed })?;
            out_lines.push(comment.asSlice())?;
            continue;
        }
        if (isDescribeCloseLine(trimmed) && describe_depths.length() > 0 && describe_depths.items[describe_depths.length() - 1] == brace_depth) {
            * = describe_depths.pop();
            let comment = OwnedBytes.init(alloc);
            comment.appendFmt("{s}// [cap-test] {s}", .{ indent, trimmed })?;
            out_lines.push(comment.asSlice())?;
            continue;
        }

        const l1 = normalizeTestCallLine(alloc, raw_line)?;
        const l2 = stripAsyncArrows(alloc, l1.asSlice())?;
        const l3 = stripAwaitKeyword(alloc, l2.asSlice())?;
        const l4 = rewriteTsExpectCalls(alloc, l3.asSlice())?;
        const bc = countBraces(l4.asSlice());
        brace_depth = if (brace_depth + bc.opens - bc.closes > 0) (brace_depth + bc.opens - bc.closes) else 0;
        out_lines.push(l4.asSlice())?;
    }

    let joined = out_lines.join(alloc, "\n")?;
    if (joined.length() == 0 || joined.asSlice()[joined.length() - 1] != '\n') joined.appendByte('\n')?;

    if (!emitted_import
        && (std.mem.indexOf(u8, joined.asSlice(), "test(") != null || std.mem.indexOf(u8, joined.asSlice(), "expect_eq(") != null))
    {
        let with_imp = OwnedBytes.init(alloc);
        const jlines = splitLines(alloc, joined.asSlice())?;
        let inserted = false;
        let ji: usize = 0;
        while (ji < jlines.length()) : (ji += 1) {
            with_imp.appendSlice(jlines.items[ji])?;
            with_imp.appendByte('\n')?;
            if (!inserted && std.mem.startsWith(u8, jlines.items[ji], "// Migrated from TypeScript")) {
                with_imp.appendSlice("\nimport { test, expect_eq } from \"cap:test\";\n")?;
                inserted = true;
            }
        }
        if (!inserted) {
            let prep = OwnedBytes.init(alloc);
            prep.appendSlice("import { test, expect_eq } from \"cap:test\";\n")?;
            prep.appendSlice(joined.asSlice())?;
            joined.clear();
            joined.appendSlice(prep.asSlice())?;
        } else {
            joined.clear();
            joined.appendSlice(with_imp.asSlice())?;
        }
    }

    if (std.mem.indexOf(u8, joined.asSlice(), "test.info()") != null) {
        const rep = replaceAllStr(alloc, joined.asSlice(), "test.info()", "({ outputDir: \"\", title: \"\", retry: 0 })")?;
        joined.clear();
        joined.appendSlice(rep.asSlice())?;
    }

    const wrapped = wrapTopLevelTestsInMain(alloc, joined.asSlice())?;
    return unmaskNonAsciiUtf8(alloc, wrapped.asSlice(), &mr.runs);
}

// ============================================================================
// Block-Level Self-Verification & Graceful Repair (Self-Hosted Parser)
// ============================================================================

struct CpScanState {
    pub in_block_comment: bool = false,
    pub in_backtick: bool = false,
}

struct CpDelims {
    pub braces: i32 = 0,
    pub parens: i32 = 0,
    pub brackets: i32 = 0,
}

fn scanCpLineDelims(line: []const u8, state: *CpScanState): CpDelims {
    let res = CpDelims{};
    let in_double = false;
    let in_single = false;
    let i: usize = 0;

    while (i < line.len) {
        const b = line[i];
        if (state.in_block_comment) {
            if (b == '*' && i + 1 < line.len && line[i + 1] == '/') { state.in_block_comment = false; i += 2; }
            else i += 1;
            continue;
        }
        if (state.in_backtick) {
            if (b == '\\' && i + 1 < line.len) { i += 2; continue; }
            if (b == '`') state.in_backtick = false;
            i += 1;
            continue;
        }
        if (in_double) {
            if (b == '\\' && i + 1 < line.len) { i += 2; continue; }
            if (b == '"') in_double = false;
            i += 1;
            continue;
        }
        if (in_single) {
            if (b == '\\' && i + 1 < line.len) { i += 2; continue; }
            if (b == '\'') in_single = false;
            i += 1;
            continue;
        }
        if (b == '/' && i + 1 < line.len && line[i + 1] == '/') break;
        if (b == '/' && i + 1 < line.len && line[i + 1] == '*') { state.in_block_comment = true; i += 2; continue; }
        if (b == '"') in_double = true;
        else if (b == '\'') in_single = true;
        else if (b == '`') state.in_backtick = true;
        else if (b == '{') res.braces += 1;
        else if (b == '}') res.braces -= 1;
        else if (b == '(') res.parens += 1;
        else if (b == ')') res.parens -= 1;
        else if (b == '[') res.brackets += 1;
        else if (b == ']') res.brackets -= 1;
        i += 1;
    }
    return res;
}

fn isTopLevelDeclStart(trimmed: []const u8): bool {
    const pfxs: [14][]const u8 = .{
        "import ", "export ", "pub ", "fn ", "async fn ", "static fn ",
        "struct ", "enum ", "class ", "type ", "trait ", "impl ", "const ", "let ",
    };
    let i: usize = 0;
    while (i < pfxs.len) : (i += 1) {
        if (std.mem.startsWith(u8, trimmed, pfxs[i])) return true;
    }
    return false;
}

fn isMemberDeclStart(trimmed: []const u8): bool {
    return isTopLevelDeclStart(trimmed)
        || std.mem.startsWith(u8, trimmed, "priv ")
        || std.mem.startsWith(u8, trimmed, "static ")
        || std.mem.startsWith(u8, trimmed, "async ");
}

fn blockLeadingIndent(block: []const u8): []const u8 {
    let start: usize = 0;
    while (start < block.len) {
        const nl = std.mem.indexOfScalarPos(u8, block, start, '\n') ?? block.len;
        const line = block[start..nl];
        if (trimBoth(line).len > 0) return leadingIndent(line);
        if (nl >= block.len) break;
        start = nl + 1;
    }
    return "";
}

fn firstNonEmptyLine(block: []const u8): []const u8 {
    let start: usize = 0;
    while (start < block.len) {
        const nl = std.mem.indexOfScalarPos(u8, block, start, '\n') ?? block.len;
        const line = trimBoth(block[start..nl]);
        if (line.len > 0) return line;
        if (nl >= block.len) break;
        start = nl + 1;
    }
    return "";
}

fn isFnBlockHeader(first_line: []const u8): bool {
    let s = trimBoth(first_line);
    s = trimStart(trimStartStr(s, "pub "));
    s = trimStart(trimStartStr(s, "priv "));
    s = trimStart(trimStartStr(s, "static "));
    s = trimStart(trimStartStr(s, "async "));
    s = trimStart(trimStartStr(s, "unsafe "));
    return std.mem.startsWith(u8, s, "fn ");
}

fn commentOutTsBlock(
    alloc: std.mem.Allocator,
    block: []const u8,
    indent: []const u8,
    reason: []const u8,
): RaiiColError!OwnedBytes {
    let out = OwnedBytes.init(alloc);
    out.appendFmt("{s}// TODO(cap-migrate): {s}\n", .{ indent, reason })?;
    const lines = splitLines(alloc, block)?;
    let stub_var = OwnedBytes.init(alloc);
    let checked_first = false;
    let i: usize = 0;
    while (i < lines.length()) : (i += 1) {
        const t = trimBoth(lines.items[i]);
        if (t.len == 0) continue;
        if (!checked_first && !std.mem.startsWith(u8, t, "//")) {
            checked_first = true;
            let rest: []const u8 = "";
            if (std.mem.startsWith(u8, t, "const ")) rest = t[6..];
            else if (std.mem.startsWith(u8, t, "let ")) rest = t[4..];
            else if (std.mem.startsWith(u8, t, "pub const ")) rest = t[10..];
            else if (std.mem.startsWith(u8, t, "pub let ")) rest = t[8..];
            if (rest.len > 0) {
                let ne: usize = 0;
                while (ne < rest.len && isPlainIdentByte(rest[ne])) : (ne += 1) {}
                const vname = rest[0..ne];
                if (vname.len > 0 && !std.mem.eql(u8, vname, "_") && isValidStartIdent(vname)) {
                    stub_var.appendSlice(vname)?;
                }
            }
        }
        if (std.mem.startsWith(u8, t, "//")) out.appendFmt("{s}{s}\n", .{ indent, t })?;
        else out.appendFmt("{s}// [ts] {s}\n", .{ indent, t })?;
    }
    if (!stub_var.isEmpty()) out.appendFmt("{s}let {s} = {{}};\n", .{ indent, stub_var.asSlice() })?;
    return out;
}

fn findFnBodyOpenBrace(block: []const u8): usize? {
    const fn_pos_opt = std.mem.indexOf(u8, block, "fn ");
    if (fn_pos_opt == null) return null;
    const lp_opt = std.mem.indexOfScalarPos(u8, block, fn_pos_opt.? + 3, '(');
    if (lp_opt == null) return null;
    const rp_opt = findMatchingDelim(block, lp_opt.?, '(', ')');
    if (rp_opt == null) return null;
    let qs = QuoteState{};
    let angle: i32 = 0;
    let i = rp_opt.? + 1;
    while (i < block.len) {
        if (!qs.inString() && block[i] == '/' && i + 1 < block.len && block[i + 1] == '/') {
            while (i < block.len && block[i] != '\n') : (i += 1) {}
            continue;
        }
        if (next_i := qs.stepSkip(block, i)) { i = next_i; continue; }
        const b = block[i];
        if (b == '<') angle += 1;
        else if (b == '>' && angle > 0) angle -= 1;
        else if (b == '{' && angle == 0) return i;
        i += 1;
    }
    return null;
}

fn splitCpBlocks(
    alloc: std.mem.Allocator,
    code: []const u8,
    member_mode: bool,
    texts: *TsStrList,
    is_code_flags: *ManagedVec<bool>,
): RaiiColError!void {
    const lines = splitLines(alloc, code)?;
    let state = CpScanState{};
    let i: usize = 0;
    while (i < lines.length()) {
        const raw = lines.items[i];
        const trimmed = trimBoth(raw);
        if (!state.in_block_comment && !state.in_backtick && (trimmed.len == 0 || std.mem.startsWith(u8, trimmed, "//"))) {
            let t = OwnedBytes.init(alloc);
            t.appendFmt("{s}\n", .{raw})?;
            texts.push(t.asSlice())?;
            is_code_flags.push(false)?;
            i += 1;
            continue;
        }
        let buf = OwnedBytes.init(alloc);
        let b_d: i32 = 0;
        let p_d: i32 = 0;
        let k_d: i32 = 0;
        let saw_brace = false;
        while (i < lines.length()) {
            const line = lines.items[i];
            const dc = scanCpLineDelims(line, &state);
            if (dc.braces != 0) saw_brace = true;
            b_d += dc.braces;
            p_d += dc.parens;
            k_d += dc.brackets;
            buf.appendFmt("{s}\n", .{line})?;
            i += 1;
            if (i >= lines.length() || state.in_block_comment || state.in_backtick) continue;
            if (b_d > 0 || p_d > 0 || k_d > 0) continue;
            if (b_d < 0) break;
            const next_t = trimBoth(lines.items[i]);
            if (saw_brace) {
                if (std.mem.startsWith(u8, next_t, "else ") || std.mem.eql(u8, next_t, "else") || std.mem.startsWith(u8, next_t, "else{")) continue;
                break;
            }
            const ce = trimEnd(splitInlineComment(line).code);
            if (ce.len > 0 && ce[ce.len - 1] == ';') break;
            const starts_decl = if (member_mode) isMemberDeclStart(next_t) else isTopLevelDeclStart(next_t);
            if (next_t.len == 0 || std.mem.startsWith(u8, next_t, "//") || starts_decl) break;
        }
        texts.push(buf.asSlice())?;
        is_code_flags.push(true)?;
    }
}

fn repairFnBlock(
    alloc: std.mem.Allocator,
    block: []const u8,
    in_class: bool,
    todo_count: *usize,
): RaiiColError!OwnedBytes {
    const indent = blockLeadingIndent(block);
    if (open_b := findFnBodyOpenBrace(block)) {
        const close_b = findMatchingDelim(block, open_b, '{', '}') ?? (std.mem.lastIndexOfScalar(u8, block, '}') ?? block.len);
        const sig = trimEnd(block[0..open_b]);
        const body_slice = if (close_b > open_b + 1) block[open_b + 1 .. close_b] else "";

        let sb_texts = TsStrList.init(alloc);
        let sb_flags = ManagedVec<bool>.init(alloc);
        splitCpBlocks(alloc, body_slice, false, &sb_texts, &sb_flags)?;

        let kept: usize = 0;
        let local_todos: usize = 0;
        let repaired_body = OwnedBytes.init(alloc);
        let si: usize = 0;
        while (si < sb_texts.count()) : (si += 1) {
            const txt = sb_texts.get(si);
            if (!sb_flags.items[si]) {
                repaired_body.appendSlice(txt)?;
            } else {
                let probe = OwnedBytes.init(alloc);
                probe.appendFmt("fn __tmp_stmt() {{\n{s}\n}}\n", .{txt})?;
                if (cpSnippetParsesOk(alloc, probe.asSlice())?) {
                    repaired_body.appendSlice(txt)?;
                    kept += 1;
                } else {
                    local_todos += 1;
                    const fb = commentOutTsBlock(alloc, txt, blockLeadingIndent(txt), "refine TS statement")?;
                    repaired_body.appendSlice(fb.asSlice())?;
                }
            }
        }
        if (kept > 0) {
            let cand = OwnedBytes.init(alloc);
            cand.appendFmt("{s} {{\n{s}{s}}}\n", .{ sig, repaired_body.asSlice(), indent })?;
            let check = OwnedBytes.init(alloc);
            if (in_class) check.appendFmt("pub class __Tmp {{\n{s}\n}}\n", .{cand.asSlice()})?;
            else check.appendSlice(cand.asSlice())?;
            if (cpSnippetParsesOk(alloc, check.asSlice())?) {
                todo_count.* += if (local_todos > 0) local_todos else 1;
                return cand;
            }
        }
        let stub = OwnedBytes.init(alloc);
        stub.appendFmt("{s} {{\n{s}    // TODO(cap-migrate): refine TS body\n", .{ sig, indent })?;
        const blines = splitLines(alloc, body_slice)?;
        let bi: usize = 0;
        while (bi < blines.length()) : (bi += 1) {
            const bt = trimBoth(blines.items[bi]);
            if (bt.len == 0) continue;
            if (std.mem.startsWith(u8, bt, "//")) stub.appendFmt("{s}    {s}\n", .{ indent, bt })?;
            else stub.appendFmt("{s}    // [ts] {s}\n", .{ indent, bt })?;
        }
        stub.appendFmt("{s}}}\n", .{indent})?;
        let check = OwnedBytes.init(alloc);
        if (in_class) check.appendFmt("pub class __Tmp {{\n{s}\n}}\n", .{stub.asSlice()})?;
        else check.appendSlice(stub.asSlice())?;
        if (cpSnippetParsesOk(alloc, check.asSlice())?) {
            todo_count.* += 1;
            return stub;
        }
    }
    todo_count.* += 1;
    return commentOutTsBlock(alloc, block, indent, "refine TS function");
}

fn repairClassBlock(alloc: std.mem.Allocator, block: []const u8, todo_count: *usize): RaiiColError!OwnedBytes {
    const indent = blockLeadingIndent(block);
    const open_opt = std.mem.indexOfScalar(u8, block, '{');
    if (open_opt == null) { todo_count.* += 1; return commentOutTsBlock(alloc, block, indent, "refine TS class"); }
    const open_b = open_opt.?;
    const close_b = findMatchingDelim(block, open_b, '{', '}') ?? (std.mem.lastIndexOfScalar(u8, block, '}') ?? block.len);
    const header = trimEnd(block[0..open_b]);
    const body_slice = if (close_b > open_b + 1) block[open_b + 1 .. close_b] else "";

    let m_texts = TsStrList.init(alloc);
    let m_flags = ManagedVec<bool>.init(alloc);
    splitCpBlocks(alloc, body_slice, true, &m_texts, &m_flags)?;
    let repaired_body = OwnedBytes.init(alloc);
    let mi: usize = 0;
    while (mi < m_texts.count()) : (mi += 1) {
        const txt = m_texts.get(mi);
        if (!m_flags.items[mi]) { repaired_body.appendSlice(txt)?; continue; }
        let wrapped = OwnedBytes.init(alloc);
        wrapped.appendFmt("pub class __Tmp {{\n{s}\n}}\n", .{txt})?;
        if (cpSnippetParsesOk(alloc, wrapped.asSlice())?) { repaired_body.appendSlice(txt)?; continue; }
        if (isFnBlockHeader(firstNonEmptyLine(txt))) {
            const rfn = repairFnBlock(alloc, txt, true, todo_count)?;
            repaired_body.appendSlice(rfn.asSlice())?;
        } else {
            todo_count.* += 1;
            const fb = commentOutTsBlock(alloc, txt, blockLeadingIndent(txt), "refine TS class member")?;
            repaired_body.appendSlice(fb.asSlice())?;
        }
    }
    let cand = OwnedBytes.init(alloc);
    cand.appendFmt("{s} {{\n{s}{s}}}\n", .{ header, repaired_body.asSlice(), indent })?;
    if (cpSnippetParsesOk(alloc, cand.asSlice())?) return cand;
    todo_count.* += 1;
    return commentOutTsBlock(alloc, block, indent, "refine TS class");
}

fn repairStructOrEnumBlock(
    alloc: std.mem.Allocator,
    block: []const u8,
    kind: []const u8,
    todo_count: *usize,
): RaiiColError!OwnedBytes {
    const indent = blockLeadingIndent(block);
    const open_opt = std.mem.indexOfScalar(u8, block, '{');
    if (open_opt == null) { todo_count.* += 1; return commentOutTsBlock(alloc, block, indent, "refine TS type"); }
    const open_b = open_opt.?;
    const close_b = findMatchingDelim(block, open_b, '{', '}') ?? (std.mem.lastIndexOfScalar(u8, block, '}') ?? block.len);
    const header = trimEnd(block[0..open_b]);
    const body_slice = if (close_b > open_b + 1) block[open_b + 1 .. close_b] else "";

    let repaired_body = OwnedBytes.init(alloc);
    const lines = splitLines(alloc, body_slice)?;
    let li: usize = 0;
    while (li < lines.length()) : (li += 1) {
        const line = lines.items[li];
        const t = trimBoth(line);
        if (t.len == 0 || std.mem.startsWith(u8, t, "//")) { repaired_body.appendFmt("{s}\n", .{line})?; continue; }
        let wrapped = OwnedBytes.init(alloc);
        wrapped.appendFmt("pub {s} __Tmp {{\n{s}\n}}\n", .{ kind, line })?;
        if (cpSnippetParsesOk(alloc, wrapped.asSlice())?) {
            repaired_body.appendFmt("{s}\n", .{line})?;
        } else {
            todo_count.* += 1;
            const li_ind = leadingIndent(line);
            repaired_body.appendFmt("{s}// TODO(cap-migrate): refine TS {s} entry\n{s}// [ts] {s}\n", .{ li_ind, kind, li_ind, t })?;
        }
    }
    let cand = OwnedBytes.init(alloc);
    cand.appendFmt("{s} {{\n{s}{s}}}\n", .{ header, repaired_body.asSlice(), indent })?;
    if (cpSnippetParsesOk(alloc, cand.asSlice())?) return cand;
    todo_count.* += 1;
    return commentOutTsBlock(alloc, block, indent, "refine TS type");
}

pub fn repairTsOutputByBlocks(alloc: std.mem.Allocator, code: []const u8, todo_count: *usize): RaiiColError!OwnedBytes {
    let b_texts = TsStrList.init(alloc);
    let b_flags = ManagedVec<bool>.init(alloc);
    splitCpBlocks(alloc, code, false, &b_texts, &b_flags)?;

    let chunks = TsStrList.init(alloc);
    let bi: usize = 0;
    while (bi < b_texts.count()) : (bi += 1) {
        const txt = b_texts.get(bi);
        if (!b_flags.items[bi] || cpSnippetParsesOk(alloc, txt)?) { chunks.push(txt)?; continue; }
        const fl = firstNonEmptyLine(txt);
        if (std.mem.startsWith(u8, fl, "pub class ") || std.mem.startsWith(u8, fl, "class ")) {
            const rc = repairClassBlock(alloc, txt, todo_count)?;
            chunks.push(rc.asSlice())?;
        } else if (std.mem.startsWith(u8, fl, "pub struct ") || std.mem.startsWith(u8, fl, "struct ")) {
            const rs = repairStructOrEnumBlock(alloc, txt, "struct", todo_count)?;
            chunks.push(rs.asSlice())?;
        } else if (std.mem.startsWith(u8, fl, "pub enum ") || std.mem.startsWith(u8, fl, "enum ")) {
            const re = repairStructOrEnumBlock(alloc, txt, "enum", todo_count)?;
            chunks.push(re.asSlice())?;
        } else if (isFnBlockHeader(fl)) {
            const rf = repairFnBlock(alloc, txt, false, todo_count)?;
            chunks.push(rf.asSlice())?;
        } else {
            const te = trimEnd(txt);
            if (te.len > 0 && te[te.len - 1] != ';' && te[te.len - 1] != '}') {
                let with_semi = OwnedBytes.init(alloc);
                with_semi.appendFmt("{s};\n", .{te})?;
                if (cpSnippetParsesOk(alloc, with_semi.asSlice())?) { chunks.push(with_semi.asSlice())?; continue; }
            }
            todo_count.* += 1;
            const fb = commentOutTsBlock(alloc, txt, blockLeadingIndent(txt), "refine TS statement")?;
            chunks.push(fb.asSlice())?;
        }
    }
    const joined = chunks.join(alloc, "")?;
    if (cpSnippetParsesOk(alloc, joined.asSlice())?) return joined;

    let acc = OwnedBytes.init(alloc);
    let ci: usize = 0;
    while (ci < chunks.count()) : (ci += 1) {
        const chunk = chunks.get(ci);
        const prev_len = acc.length();
        acc.appendSlice(chunk)?;
        const ct = trimBoth(chunk);
        if (ct.len > 0 && !std.mem.startsWith(u8, ct, "//") && !cpSnippetParsesOk(alloc, acc.asSlice())?) {
            acc.truncate(prev_len);
            todo_count.* += 1;
            const fb = commentOutTsBlock(alloc, chunk, blockLeadingIndent(chunk), "refine TS block")?;
            acc.appendSlice(fb.asSlice())?;
        }
    }
    return acc;
}
