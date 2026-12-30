// cpc_cp/src/migrate/ts.cp
// TypeScript -> CP High-Success-Rate Structural Transpiler (`cap from -ts`) & `TsMigrator` orchestrator.
// 1:1 lossless port of `cpc/src/migrate/ts.rs` using 100% Safe CP + `cap:col`.

import std from "std";
import { ManagedVec, OwnedBytes, ManagedStringMap, RaiiColError } from "cap:col";
import {
    TsStrList,
    QuoteState,
    isIdentByte,
    isPlainIdentByte,
    trimStart,
    trimEnd,
    trimBoth,
    leadingIndent,
    trimStartStr,
    trimEndChar,
    isAllPlainIdent,
    isValidStartIdent,
    splitLines,
    maskNonAsciiUtf8,
    unmaskNonAsciiUtf8,
    convertSingleQuotedStrings,
    splitInlineComment,
    countBraces,
    countParensBrackets,
    countBackticks,
    hasHeaderBodyLbrace,
    replaceOutsideStrings,
    splitTopLevel,
    findMatchingDelim,
    isComplexTsType,
    simplifyTsGenerics,
    mapTsType,
    cleanMappedType,
    defaultValueForCpType,
    cpSnippetParsesOk,
} from "./ts_util.cp";
import {
    convertTemplateInterpolations,
    sanitizeRegexLiterals,
    rewritePlaywrightDollarMethods,
    stringifyBrowserEvalCallbacks,
    hasUnclosedSymbolCall,
    isDynamicMetaprogramming,
    convertTsExpr,
} from "./ts_expr.cp";
import {
    SwitchState,
    tryConvertTryCatch,
    tryConvertForOfLoop,
    tryConvertCForLoop,
    wrapSingleLineControlFlow,
    wrapMultilineBracelessControlFlow,
    tryConvertObjectMethodShorthand,
    peekNextCodeLine,
    maybeAppendSemicolon,
    isTsTestFile,
    stripAwaitKeyword,
    lowerTsTestToCapTest,
    repairTsOutputByBlocks,
} from "./ts_stmt.cp";
import {
    convertImportExport,
    convertTsParams,
    methodBodyMutatesSelf,
    extractClassMethodSigInfo,
    collectClassMutatingMethods,
    tryConvertFunctionDecl,
    tryConvertTopLevelArrowFn,
    tryConvertClassMember,
    convertFieldLine,
    promoteMutatedConsts,
    insertAfterBanner,
} from "./ts_decl.cp";

pub struct TsTranspileResult {
    pub cp_code: OwnedBytes,
    pub todo_count: usize = 0,
    pub opt_notes: TsStrList,

    ~init() {
        _.cp_code.~init();
        _.opt_notes.~init();
    }
}

/// Top-level TypeScript -> CP Migrator orchestrator.
pub struct TsMigrator {
    pub alloc: std.mem.Allocator,

    pub static fn init(alloc: std.mem.Allocator): TsMigrator {
        return TsMigrator{ alloc: alloc };
    }

    pub fn transpile(src: []const u8, rel_path: []const u8): RaiiColError!TsTranspileResult {
        return transpileTsToCp(_.alloc, src, rel_path);
    }

    pub fn migrate(src: []const u8): RaiiColError!OwnedBytes {
        return migrateTsSource(_.alloc, src);
    }
}

// ============================================================================
// Main Transpiler Entry Point (`transpileTsToCp` & `migrateTsSource`)
// ============================================================================

fn updateTypeDepths(s: []const u8, br: *i32, pa: *i32, an: *i32, bk: *i32) {
    const sp = splitInlineComment(s);
    const code = sp.code;
    let qs = QuoteState{};
    let i: usize = 0;
    while (i < code.len) {
        if (next_i := qs.stepSkip(code, i)) { i = next_i; continue; }
        const b = code[i];
        if (b == '{') br.* += 1;
        else if (b == '}') br.* -= 1;
        else if (b == '(') pa.* += 1;
        else if (b == ')') pa.* -= 1;
        else if (b == '<') an.* += 1;
        else if (b == '>' && !(i > 0 && code[i - 1] == '=') && an.* > 0) an.* -= 1;
        else if (b == '[') bk.* += 1;
        else if (b == ']') bk.* -= 1;
        i += 1;
    }
}

fn countAngleDelta(s: []const u8): i32 {
    let delta: i32 = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (s[i] == '<') delta += 1;
        else if (s[i] == '>') delta -= 1;
    }
    return delta;
}

pub fn transpileTsToCp(
    alloc: std.mem.Allocator,
    source_raw: []const u8,
    rel_path: []const u8,
): RaiiColError!TsTranspileResult {
    const mr = maskNonAsciiUtf8(alloc, source_raw)?;
    const source = mr.masked.asSlice();
    let out = OwnedBytes.init(alloc);
    out.reserve(source.len + 512)?;
    let todo_count: usize = 0;
    let opt_notes = TsStrList.init(alloc);

    let saw_interface = false;
    let saw_var = false;
    let saw_try_catch = false;
    let saw_complex_type = false;
    let saw_arrow_to_fn = false;
    let saw_mut_self = false;
    let saw_promise_combinator = false;

    out.appendFmt("// Migrated from TypeScript ({s}) via cap from -ts\n\n", .{rel_path})?;

    const pre0 = stringifyBrowserEvalCallbacks(alloc, source)?;
    const pre_eval = rewritePlaywrightDollarMethods(alloc, pre0.asSlice())?;
    const lines_vec = splitLines(alloc, pre_eval.asSlice())?;
    const lines = lines_vec.asSlice();
    const total = lines.len;

    let brace_depth: i32 = 0;
    let has_async_fn = false;
    let async_fn_depth: i32 = 0;
    let for_init_vars = ManagedStringMap<bool>.init(alloc);
    let paren_depth: i32 = 0;
    let bracket_depth: i32 = 0;
    let in_block_comment = false;
    let in_backtick_template = false;
    let in_interface = false;
    let interface_depth: i32 = 0;
    let in_class = false;
    let class_depth: i32 = 0;
    let in_constructor = false;
    let constructor_depth: i32 = 0;
    let current_class_name = OwnedBytes.init(alloc);
    let current_class_mutating = ManagedStringMap<bool>.init(alloc);
    let skip_brace_depth: i32 = 0;
    let namespace_depths = ManagedVec<i32>.init(alloc);
    let namespace_names = TsStrList.init(alloc);
    let switch_depths = ManagedVec<i32>.init(alloc);
    let switch_in_arm = ManagedVec<bool>.init(alloc);
    let switch_pending = TsStrList.init(alloc);

    let i: usize = 0;
    while (i < total) {
        const raw_line = lines[i];
        const indent = leadingIndent(raw_line);
        let trimmed = trimBoth(raw_line);

        if (has_async_fn && brace_depth <= async_fn_depth) has_async_fn = false;
        if (!has_async_fn
            && (std.mem.indexOf(u8, trimmed, "async function ") != null
                || std.mem.startsWith(u8, trimmed, "async fn ")
                || std.mem.startsWith(u8, trimmed, "pub async fn ")
                || std.mem.indexOf(u8, trimmed, "async (") != null
                || std.mem.indexOf(u8, trimmed, "async(") != null)
            && std.mem.indexOfScalar(u8, trimmed, '{') != null)
        {
            has_async_fn = true;
            async_fn_depth = brace_depth;
        }

        // 0. Inside multi-line backtick template string
        if (in_backtick_template) {
            let conv = convertTemplateInterpolations(alloc, raw_line, &todo_count)?;
            const still_in = countBackticks(raw_line, true);
            if (!still_in) {
                if (bt_pos := std.mem.lastIndexOfScalar(u8, conv.asSlice(), '`')) {
                    const tail = conv.asSlice()[bt_pos + 1 ..];
                    if (as_pos := std.mem.indexOf(u8, tail, " as ")) {
                        const tt = trimEnd(tail);
                        const end_tok: []const u8 = if (std.mem.endsWith(u8, tt, ";")) ";" else if (std.mem.endsWith(u8, tt, ",")) "," else "";
                        let fixed = OwnedBytes.init(alloc);
                        fixed.appendFmt("{s}{s}{s}", .{ conv.asSlice()[0 .. bt_pos + 1], tail[0..as_pos], end_tok })?;
                        conv.clear();
                        conv.appendSlice(fixed.asSlice())?;
                    }
                }
            }
            out.appendFmt("{s}\n", .{conv.asSlice()})?;
            in_backtick_template = still_in;
            i += 1;
            continue;
        }

        // 0.5 Top-level async arrow IIFE
        if (brace_depth == 0
            && (std.mem.eql(u8, trimmed, "(async () => {")
                || std.mem.eql(u8, trimmed, "void (async () => {")
                || std.mem.eql(u8, trimmed, ";(async () => {")))
        {
            brace_depth += 1;
            out.appendFmt("{s}async fn __cp_iife_main() {{\n", .{indent})?;
            i += 1;
            continue;
        }
        if (brace_depth == 1
            && (std.mem.eql(u8, trimmed, "})();")
                || std.mem.eql(u8, trimmed, "})()")
                || std.mem.eql(u8, trimmed, "})().catch(console.error);")))
        {
            brace_depth = 0;
            out.appendFmt("{s}}}\n", .{indent})?;
            i += 1;
            continue;
        }

        // 1. Block comments `/* ... */`
        if (in_block_comment) {
            out.appendFmt("{s}\n", .{raw_line})?;
            if (std.mem.indexOf(u8, trimmed, "*/") != null) in_block_comment = false;
            i += 1;
            continue;
        }
        if (std.mem.startsWith(u8, trimmed, "/*")) {
            if (end_c := std.mem.indexOf(u8, trimmed, "*/")) {
                const rest_after = trimBoth(trimmed[end_c + 2 ..]);
                if (rest_after.len == 0) {
                    out.appendFmt("{s}\n", .{raw_line})?;
                    i += 1;
                    continue;
                }
                out.appendFmt("{s}{s}\n", .{ indent, trimmed[0 .. end_c + 2] })?;
                trimmed = rest_after;
            } else {
                out.appendFmt("{s}\n", .{raw_line})?;
                in_block_comment = true;
                i += 1;
                continue;
            }
        }

        // 2. Skip commented-out TS ambient/dynamic blocks
        if (skip_brace_depth > 0) {
            const bc = countBraces(trimmed);
            skip_brace_depth += bc.opens - bc.closes;
            out.appendFmt("{s}// [ts-skip] {s}\n", .{ indent, trimmed })?;
            if (skip_brace_depth <= 0) skip_brace_depth = 0;
            i += 1;
            continue;
        }

        // 3. Blank lines and `//` comments
        if (trimmed.len == 0) { out.appendByte('\n')?; i += 1; continue; }
        if (std.mem.startsWith(u8, trimmed, "//")) { out.appendFmt("{s}\n", .{raw_line})?; i += 1; continue; }

        // 3.5 Unwrap `namespace Foo {`
        if (brace_depth == 0 && (std.mem.startsWith(u8, trimmed, "export namespace ") || std.mem.startsWith(u8, trimmed, "namespace "))) {
            const rest = trimBoth(trimStartStr(trimStartStr(trimmed, "export "), "namespace "));
            let ne: usize = 0;
            while (ne < rest.len && isPlainIdentByte(rest[ne])) : (ne += 1) {}
            const ns_name = if (ne > 0) rest[0..ne] else "ns";
            namespace_depths.push(brace_depth)?;
            namespace_names.push(ns_name)?;
            out.appendFmt("{s}// [cap-migrate] namespace {s} {{\n", .{ indent, ns_name })?;
            i += 1;
            continue;
        }
        if (std.mem.eql(u8, trimmed, "}") && !in_interface && !in_class && namespace_depths.length() > 0) {
            const last_ns_d = namespace_depths.items[namespace_depths.length() - 1];
            if (brace_depth == last_ns_d) {
                * = namespace_depths.pop();
                const ns_name = namespace_names.get(namespace_depths.length());
                out.appendFmt("{s}// [cap-migrate] }} // end namespace {s}\n", .{ indent, ns_name })?;
                i += 1;
                continue;
            }
        }

        // 4. Multi-line `import ... from "..."` and `export { ... } from "..."`
        if (brace_depth == 0
            && (std.mem.startsWith(u8, trimmed, "import ")
                || std.mem.startsWith(u8, trimmed, "export * ")
                || std.mem.startsWith(u8, trimmed, "export {")
                || std.mem.startsWith(u8, trimmed, "export type {")))
        {
            let combined = OwnedBytes.fromSlice(alloc, trimmed)?;
            let j = i;
            const needs_from = std.mem.startsWith(u8, trimmed, "import ")
                || std.mem.startsWith(u8, trimmed, "export * ")
                || std.mem.indexOfScalar(u8, trimmed, '{') != null;
            if (needs_from
                && std.mem.indexOf(u8, combined.asSlice(), " from ") == null
                && !std.mem.startsWith(u8, trimmed, "import \"")
                && !std.mem.startsWith(u8, trimmed, "import '"))
            {
                while (j + 1 < total) {
                    j += 1;
                    const nt = trimBoth(lines[j]);
                    combined.appendByte(' ')?;
                    combined.appendSlice(nt)?;
                    if (std.mem.indexOf(u8, nt, " from ") != null
                        || std.mem.endsWith(u8, nt, ";")
                        || std.mem.endsWith(u8, nt, "\"")
                        || std.mem.endsWith(u8, nt, "'"))
                    {
                        break;
                    }
                }
            }
            const conv = convertImportExport(alloc, combined.asSlice())?;
            out.appendFmt("{s}{s}\n", .{ indent, conv.asSlice() })?;
            i = j + 1;
            continue;
        }

        // 5. `declare ...` ambient declarations
        if (brace_depth == 0 && (std.mem.startsWith(u8, trimmed, "declare ") || std.mem.startsWith(u8, trimmed, "export declare "))) {
            let bc = countBraces(trimmed);
            let pb = countParensBrackets(trimmed);
            let angle = countAngleDelta(trimmed);
            out.appendFmt("{s}// [ts-declare] {s}\n", .{ indent, trimmed })?;
            let j = i;
            while ((pb.parens > 0 || pb.brackets > 0 || angle > 0) && bc.opens <= bc.closes && j + 1 < total) {
                j += 1;
                const nt = trimBoth(lines[j]);
                const dp = countParensBrackets(nt);
                const db = countBraces(nt);
                pb.parens += dp.parens;
                pb.brackets += dp.brackets;
                bc.opens += db.opens;
                bc.closes += db.closes;
                angle += countAngleDelta(nt);
                out.appendFmt("{s}// [ts-declare] {s}\n", .{ indent, nt })?;
            }
            if (bc.opens > bc.closes) skip_brace_depth = bc.opens - bc.closes;
            i = j + 1;
            continue;
        }

        // 6. `interface Foo` -> `struct Foo`
        if (brace_depth == 0 && (std.mem.startsWith(u8, trimmed, "export interface ") || std.mem.startsWith(u8, trimmed, "interface "))) {
            saw_interface = true;
            const is_pub = std.mem.startsWith(u8, trimmed, "export ");
            let header = OwnedBytes.fromSlice(alloc, trimmed)?;
            let j = i;
            while (!hasHeaderBodyLbrace(header.asSlice()) && j + 1 < total) {
                j += 1;
                header.appendByte(' ')?;
                header.appendSlice(trimBoth(lines[j]))?;
            }
            const rest = trimBoth(trimStartStr(trimStartStr(header.asSlice(), "export "), "interface "));
            let ne: usize = 0;
            while (ne < rest.len && isPlainIdentByte(rest[ne])) : (ne += 1) {}
            const name = rest[0..ne];
            const after_name = trimBoth(rest[ne..]);
            let generics = OwnedBytes.init(alloc);
            let after_gen = after_name;
            if (after_name.len > 0 && after_name[0] == '<') {
                if (gt := findMatchingDelim(after_name, 0, '<', '>')) {
                    const g = simplifyTsGenerics(alloc, after_name[0 .. gt + 1])?;
                    generics.appendSlice(g.asSlice())?;
                    after_gen = trimBoth(after_name[gt + 1 ..]);
                }
            }
            const pub_kw: []const u8 = if (is_pub) "pub " else "";
            const bc = countBraces(after_gen);
            if (bc.opens > bc.closes) {
                in_interface = true;
                interface_depth = brace_depth + (bc.opens - bc.closes);
                brace_depth += bc.opens - bc.closes;
                out.appendFmt("{s}{s}struct {s}{s} {{\n", .{ indent, pub_kw, name, generics.asSlice() })?;
            } else {
                out.appendFmt("{s}{s}struct {s}{s} {{}}\n", .{ indent, pub_kw, name, generics.asSlice() })?;
            }
            i = j + 1;
            continue;
        }

        // 7. Inside interface (now CP struct)
        if (in_interface && brace_depth == interface_depth) {
            if (std.mem.eql(u8, trimmed, "}") || std.mem.eql(u8, trimmed, "};")) {
                in_interface = false;
                brace_depth -= 1;
                out.appendFmt("{s}}}\n", .{indent})?;
                i += 1;
                continue;
            }
            let field_src = OwnedBytes.fromSlice(alloc, trimmed)?;
            let j = i;
            let pb = countParensBrackets(field_src.asSlice());
            let bc = countBraces(field_src.asSlice());
            if (bc.opens > bc.closes && pb.parens == 0 && pb.brackets == 0) {
                const col = std.mem.indexOfScalar(u8, trimmed, ':') ?? trimmed.len;
                let raw_fn = trimBoth(trimmed[0..col]);
                raw_fn = trimBoth(trimStartStr(trimStartStr(trimStartStr(trimStartStr(raw_fn, "public "), "private "), "protected "), "readonly "));
                const fname = trimBoth(trimEndChar(raw_fn, '?'));
                todo_count += 1;
                skip_brace_depth = bc.opens - bc.closes;
                if (isAllPlainIdent(fname)) {
                    out.appendFmt("{s}{s}: string = \"\"; // TODO(cap-migrate): flatten nested inline type\n", .{ indent, fname })?;
                } else {
                    out.appendFmt("{s}// [ts-iface] {s} (flattened nested inline type)\n", .{ indent, trimmed })?;
                }
                i += 1;
                continue;
            }
            while ((pb.parens > 0 || pb.brackets > 0 || bc.opens > bc.closes) && j + 1 < total) {
                j += 1;
                const nt = trimBoth(lines[j]);
                field_src.appendByte(' ')?;
                field_src.appendSlice(nt)?;
                const dp = countParensBrackets(nt);
                const db = countBraces(nt);
                pb.parens += dp.parens;
                pb.brackets += dp.brackets;
                bc.opens += db.opens;
                bc.closes += db.closes;
            }
            if (fl := convertFieldLine(alloc, field_src.asSlice(), indent, true, &todo_count)?) {
                out.appendFmt("{s}\n", .{fl.asSlice()})?;
            } else {
                out.appendFmt("{s}// [ts-iface] {s}\n", .{ indent, field_src.asSlice() })?;
            }
            i = j + 1;
            continue;
        }

        // 8. `type Foo = ...`
        if (brace_depth == 0 && (std.mem.startsWith(u8, trimmed, "export type ") || std.mem.startsWith(u8, trimmed, "type "))) {
            const is_pub = std.mem.startsWith(u8, trimmed, "export ");
            let full = OwnedBytes.fromSlice(alloc, trimmed)?;
            let j = i;
            let b_br: i32 = 0;
            let b_pa: i32 = 0;
            let b_an: i32 = 0;
            let b_bk: i32 = 0;
            updateTypeDepths(trimmed, &b_br, &b_pa, &b_an, &b_bk);
            while (j + 1 < total) {
                const nt = trimBoth(lines[j + 1]);
                const ft = trimEnd(full.asSlice());
                const continues = b_br > 0 || b_pa > 0 || b_an > 0 || b_bk > 0
                    || std.mem.indexOfScalar(u8, full.asSlice(), '=') == null
                    || std.mem.endsWith(u8, ft, "=") || std.mem.endsWith(u8, ft, "|") || std.mem.endsWith(u8, ft, "&")
                    || std.mem.endsWith(u8, ft, "?") || std.mem.endsWith(u8, ft, ":") || std.mem.endsWith(u8, ft, "extends")
                    || std.mem.startsWith(u8, nt, "|") || std.mem.startsWith(u8, nt, "&")
                    || std.mem.startsWith(u8, nt, "?") || std.mem.startsWith(u8, nt, ":") || std.mem.startsWith(u8, nt, "extends ");
                if (!continues) break;
                j += 1;
                full.appendByte(' ')?;
                full.appendSlice(nt)?;
                updateTypeDepths(nt, &b_br, &b_pa, &b_an, &b_bk);
            }

            const rest = trimBoth(trimStartStr(trimStartStr(full.asSlice(), "export "), "type "));
            let ne: usize = 0;
            while (ne < rest.len && isPlainIdentByte(rest[ne])) : (ne += 1) {}
            const tname = rest[0..ne];
            const after_name = trimBoth(rest[ne..]);
            let generics = OwnedBytes.init(alloc);
            let after_gen = after_name;
            if (after_name.len > 0 && after_name[0] == '<') {
                if (gt := findMatchingDelim(after_name, 0, '<', '>')) {
                    const g = simplifyTsGenerics(alloc, after_name[0 .. gt + 1])?;
                    generics.appendSlice(g.asSlice())?;
                    after_gen = trimBoth(after_name[gt + 1 ..]);
                }
            }
            const rhs = if (eq := std.mem.indexOfScalar(u8, after_gen, '=')) trimBoth(trimEndChar(trimBoth(after_gen[eq + 1 ..]), ';')) else "string";
            const pub_kw: []const u8 = if (is_pub) "pub " else "";

            let is_simple_fn = false;
            let fn_cp: usize = 0;
            if (rhs.len > 0 && rhs[0] == '(' && generics.isEmpty()) {
                if (cp := findMatchingDelim(rhs, 0, '(', ')')) {
                    if (std.mem.startsWith(u8, trimStart(rhs[cp + 1 ..]), "=>")) {
                        is_simple_fn = true;
                        fn_cp = cp;
                    }
                }
            }
            const union_parts = splitTopLevel(alloc, rhs, '|')?;
            if (is_simple_fn) {
                const p_raw = rhs[1..fn_cp];
                const r_raw = trimBoth(trimStart(rhs[fn_cp + 1 ..])[2..]);
                const pr = convertTsParams(alloc, p_raw, false, &todo_count)?;
                const pjoined = pr.params.join(alloc, ", ")?;
                let ret_mapped = OwnedBytes.init(alloc);
                if (std.mem.eql(u8, r_raw, "void") || std.mem.eql(u8, r_raw, "Promise<void>")) {
                    ret_mapped.appendSlice("void")?;
                } else {
                    const m = mapTsType(alloc, r_raw, &todo_count)?;
                    const cm = cleanMappedType(m.asSlice());
                    ret_mapped.appendSlice(if (cm.len > 0) cm else "void")?;
                }
                out.appendFmt("{s}{s}type {s} = fn({s}) {s};\n", .{ indent, pub_kw, tname, pjoined.asSlice(), ret_mapped.asSlice() })?;
            } else if (!generics.isEmpty() || isComplexTsType(rhs) || union_parts.count() > 2) {
                saw_complex_type = true;
                todo_count += 1;
                if (generics.isEmpty()) {
                    out.appendFmt("{s}{s}type {s} = string; // TODO(cap-migrate): complex TS conditional/mapped type\n", .{ indent, pub_kw, tname })?;
                } else {
                    out.appendFmt("{s}{s}type {s} = string; // TODO(cap-migrate): complex TS conditional/mapped type [generics: {s}]\n", .{ indent, pub_kw, tname, generics.asSlice() })?;
                }
            } else {
                const mapped = mapTsType(alloc, rhs, &todo_count)?;
                const cm = cleanMappedType(mapped.asSlice());
                const clean: []const u8 = if (cm.len == 0 || std.mem.eql(u8, cm, "void")) "string" else cm;
                out.appendFmt("{s}{s}type {s} = {s};\n", .{ indent, pub_kw, tname, clean })?;
            }
            i = j + 1;
            continue;
        }

        // 9. `enum E`
        if (brace_depth == 0
            && (std.mem.startsWith(u8, trimmed, "export enum ")
                || std.mem.startsWith(u8, trimmed, "export const enum ")
                || std.mem.startsWith(u8, trimmed, "const enum ")
                || std.mem.startsWith(u8, trimmed, "enum ")))
        {
            const is_pub = std.mem.startsWith(u8, trimmed, "export ");
            const rest = trimBoth(trimStartStr(trimStartStr(trimStartStr(trimmed, "export "), "const "), "enum "));
            const pub_kw: []const u8 = if (is_pub) "pub " else "";
            const conv = convertSingleQuotedStrings(alloc, rest)?;
            const bc = countBraces(conv.asSlice());
            brace_depth += bc.opens - bc.closes;
            out.appendFmt("{s}{s}enum {s}\n", .{ indent, pub_kw, conv.asSlice() })?;
            i += 1;
            continue;
        }

        // 10. `class C`
        if (!in_class
            && (std.mem.startsWith(u8, trimmed, "export class ")
                || std.mem.startsWith(u8, trimmed, "export default class ")
                || std.mem.startsWith(u8, trimmed, "export abstract class ")
                || std.mem.startsWith(u8, trimmed, "abstract class ")
                || std.mem.startsWith(u8, trimmed, "class ")))
        {
            const is_pub = std.mem.startsWith(u8, trimmed, "export ");
            let header = OwnedBytes.fromSlice(alloc, trimmed)?;
            let j = i;
            while (!hasHeaderBodyLbrace(header.asSlice()) && j + 1 < total) {
                j += 1;
                header.appendByte(' ')?;
                header.appendSlice(trimBoth(lines[j]))?;
            }
            const rest = trimBoth(trimStartStr(trimStartStr(trimStartStr(trimStartStr(header.asSlice(), "export "), "default "), "abstract "), "class "));
            let ne: usize = 0;
            while (ne < rest.len && isPlainIdentByte(rest[ne])) : (ne += 1) {}
            const cname = rest[0..ne];
            const after_name = trimBoth(rest[ne..]);
            let generics = OwnedBytes.init(alloc);
            let after_gen = after_name;
            if (after_name.len > 0 && after_name[0] == '<') {
                if (gt := findMatchingDelim(after_name, 0, '<', '>')) {
                    const g = simplifyTsGenerics(alloc, after_name[0 .. gt + 1])?;
                    generics.appendSlice(g.asSlice())?;
                    after_gen = trimBoth(after_name[gt + 1 ..]);
                }
            }
            let extends_clause = OwnedBytes.init(alloc);
            if (ep := std.mem.indexOf(u8, after_gen, "extends ")) {
                const ext_rest = trimBoth(after_gen[ep + 8 ..]);
                let be: usize = 0;
                while (be < ext_rest.len && isPlainIdentByte(ext_rest[be])) : (be += 1) {}
                const base = ext_rest[0..be];
                if (base.len > 0 && !std.mem.eql(u8, base, "Error")) {
                    extends_clause.appendFmt(" extends {s}", .{base})?;
                }
            }
            const pub_kw: []const u8 = if (is_pub) "pub " else "";
            const bc = countBraces(after_gen);
            if (bc.opens > bc.closes) {
                in_class = true;
                class_depth = brace_depth + (bc.opens - bc.closes);
                brace_depth += bc.opens - bc.closes;
                current_class_name.clear();
                current_class_name.appendSlice(cname)?;
                collectClassMutatingMethods(alloc, lines, j + 1, &current_class_mutating)?;
                out.appendFmt("{s}{s}class {s}{s}{s} {{\n", .{ indent, pub_kw, cname, generics.asSlice(), extends_clause.asSlice() })?;
            } else {
                out.appendFmt("{s}{s}class {s}{s}{s} {{}}\n", .{ indent, pub_kw, cname, generics.asSlice(), extends_clause.asSlice() })?;
            }
            i = j + 1;
            continue;
        }

        // 10.5 Inside `constructor` (`pub static fn init`)
        if (in_constructor) {
            if ((std.mem.eql(u8, trimmed, "}") || std.mem.eql(u8, trimmed, "};")) && brace_depth == constructor_depth) {
                in_constructor = false;
                brace_depth -= 1;
                out.appendFmt("{s}    return self_val;\n{s}}}\n", .{ indent, indent })?;
                i += 1;
                continue;
            }
            if (std.mem.startsWith(u8, trimmed, "super(") || std.mem.startsWith(u8, trimmed, "super ")) {
                let pb = countParensBrackets(trimmed);
                let j = i;
                out.appendFmt("{s}// [cap-migrate] {s}\n", .{ indent, trimmed })?;
                while ((pb.parens > 0 || pb.brackets > 0) && j + 1 < total) {
                    j += 1;
                    const nt = trimBoth(lines[j]);
                    const dp = countParensBrackets(nt);
                    pb.parens += dp.parens;
                    pb.brackets += dp.brackets;
                    out.appendFmt("{s}// [cap-migrate] {s}\n", .{ indent, nt })?;
                }
                i = j + 1;
                continue;
            }
        }

        // 11. Direct members of `class C`
        if (in_class && brace_depth == class_depth) {
            if (std.mem.eql(u8, trimmed, "}") || std.mem.eql(u8, trimmed, "};")) {
                in_class = false;
                current_class_name.clear();
                current_class_mutating.clearRetainingCapacity();
                brace_depth -= 1;
                out.appendFmt("{s}}}\n", .{indent})?;
                i += 1;
                continue;
            }
            let sig = OwnedBytes.fromSlice(alloc, trimmed)?;
            let j = i;
            if (std.mem.indexOfScalar(u8, sig.asSlice(), '(') != null
                && std.mem.indexOfScalar(u8, sig.asSlice(), '{') == null
                && !std.mem.endsWith(u8, sig.asSlice(), ";"))
            {
                while (j + 1 < total && std.mem.indexOfScalar(u8, sig.asSlice(), '{') == null && !std.mem.endsWith(u8, sig.asSlice(), ";")) {
                    j += 1;
                    sig.appendByte(' ')?;
                    sig.appendSlice(trimBoth(lines[j]))?;
                }
            }
            const direct_mutates = methodBodyMutatesSelf(lines, j);
            let graph_mutates = false;
            if (info := extractClassMethodSigInfo(alloc, sig.asSlice())?) {
                graph_mutates = info.is_setter || current_class_mutating.contains(info.name.asSlice());
            }
            const mutates = direct_mutates || graph_mutates;
            if (cm := tryConvertClassMember(alloc, sig.asSlice(), indent, current_class_name.asSlice(), mutates, &todo_count)?) {
                if (mutates) saw_mut_self = true;
                let fi: usize = 0;
                while (fi < cm.ctor_field_names.count()) : (fi += 1) {
                    const fnm = cm.ctor_field_names.get(fi);
                    const fty = cm.ctor_field_types.get(fi);
                    const def = defaultValueForCpType(fty);
                    if (def.len > 0) out.appendFmt("{s}{s}: {s} = {s};\n", .{ indent, fnm, fty, def })?;
                    else out.appendFmt("{s}{s}: {s};\n", .{ indent, fnm, fty })?;
                }
                const bc = countBraces(cm.line.asSlice());
                brace_depth += bc.opens - bc.closes;
                if (std.mem.indexOf(u8, cm.line.asSlice(), "pub static fn init(") != null && bc.opens > bc.closes) {
                    in_constructor = true;
                    constructor_depth = brace_depth;
                }
                out.appendFmt("{s}\n", .{cm.line.asSlice()})?;
                i = j + 1;
                continue;
            }
            if (fl := convertFieldLine(alloc, sig.asSlice(), indent, false, &todo_count)?) {
                const bc = countBraces(fl.asSlice());
                brace_depth += bc.opens - bc.closes;
                out.appendFmt("{s}\n", .{fl.asSlice()})?;
                i = j + 1;
                continue;
            }
        }

        // 12. `function` declarations
        if (std.mem.startsWith(u8, trimmed, "export function ")
            || std.mem.startsWith(u8, trimmed, "export async function ")
            || std.mem.startsWith(u8, trimmed, "export default function ")
            || std.mem.startsWith(u8, trimmed, "export default async function ")
            || std.mem.startsWith(u8, trimmed, "async function ")
            || std.mem.startsWith(u8, trimmed, "function "))
        {
            let sig = OwnedBytes.fromSlice(alloc, trimmed)?;
            let j = i;
            let pb = countParensBrackets(sig.asSlice());
            while (j + 1 < total) {
                let has_b = false;
                if (lp := std.mem.indexOfScalar(u8, sig.asSlice(), '(')) {
                    if (rp := findMatchingDelim(sig.asSlice(), lp, '(', ')')) {
                        has_b = std.mem.indexOfScalar(u8, sig.asSlice()[rp + 1 ..], '{') != null;
                    }
                }
                if (pb.parens <= 0 && (has_b || std.mem.endsWith(u8, sig.asSlice(), ";"))) break;
                j += 1;
                const nt = trimBoth(lines[j]);
                sig.appendByte(' ')?;
                sig.appendSlice(nt)?;
                pb.parens += countParensBrackets(nt).parens;
            }
            if (cfn := tryConvertFunctionDecl(alloc, sig.asSlice(), indent, &todo_count)?) {
                const bc = countBraces(cfn.asSlice());
                brace_depth += bc.opens - bc.closes;
                out.appendFmt("{s}\n", .{cfn.asSlice()})?;
                i = j + 1;
                continue;
            }
        }

        // 13. Top-level arrow functions
        if (brace_depth == 0
            && (std.mem.startsWith(u8, trimmed, "export const ")
                || std.mem.startsWith(u8, trimmed, "const ")
                || std.mem.startsWith(u8, trimmed, "export let ")
                || std.mem.startsWith(u8, trimmed, "let "))
            && std.mem.indexOfScalar(u8, trimmed, '=') != null)
        {
            let cand = OwnedBytes.fromSlice(alloc, trimmed)?;
            let j = i;
            let pb = countParensBrackets(cand.asSlice());
            let lim: usize = 0;
            while (std.mem.indexOf(u8, cand.asSlice(), "=>") == null
                && (pb.parens > 0 || pb.brackets > 0 || std.mem.endsWith(u8, trimEnd(cand.asSlice()), "="))
                && j + 1 < total && lim < 25)
            {
                j += 1;
                lim += 1;
                const nt = trimBoth(lines[j]);
                cand.appendByte(' ')?;
                cand.appendSlice(nt)?;
                const dp = countParensBrackets(nt);
                pb.parens += dp.parens;
                pb.brackets += dp.brackets;
            }
            if (std.mem.endsWith(u8, trimEnd(cand.asSlice()), "=>") && j + 1 < total) {
                j += 1;
                const nt = trimBoth(lines[j]);
                cand.appendByte(' ')?;
                cand.appendSlice(nt)?;
            }
            if (std.mem.indexOf(u8, cand.asSlice(), "=>") != null) {
                if (conv_arr := tryConvertTopLevelArrowFn(alloc, cand.asSlice(), indent, &todo_count)?) {
                    saw_arrow_to_fn = true;
                    const bc = countBraces(conv_arr.asSlice());
                    brace_depth += bc.opens - bc.closes;
                    const dp = countParensBrackets(conv_arr.asSlice());
                    paren_depth = if (paren_depth + dp.parens > 0) (paren_depth + dp.parens) else 0;
                    bracket_depth = if (bracket_depth + dp.brackets > 0) (bracket_depth + dp.brackets) else 0;
                    out.appendFmt("{s}\n", .{conv_arr.asSlice()})?;
                    i = j + 1;
                    continue;
                }
            }
        }

        // 14. Top-level `export const` / `export let`
        if (brace_depth == 0 && (std.mem.startsWith(u8, trimmed, "export const ") || std.mem.startsWith(u8, trimmed, "export let "))) {
            let joined = OwnedBytes.fromSlice(alloc, trimmed[7..])?;
            let j = i;
            while (j + 1 < total) {
                const nt = trimBoth(lines[j + 1]);
                if (std.mem.startsWith(u8, nt, "? ")
                    || std.mem.startsWith(u8, nt, ": ")
                    || std.mem.endsWith(u8, trimEnd(joined.asSlice()), "=")
                    || hasUnclosedSymbolCall(joined.asSlice()))
                {
                    j += 1;
                    joined.appendByte(' ')?;
                    joined.appendSlice(nt)?;
                } else {
                    break;
                }
            }
            const conv = convertTsExpr(alloc, joined.asSlice(), &todo_count)?;
            const dp = countParensBrackets(conv.asSlice());
            paren_depth = if (paren_depth + dp.parens > 0) (paren_depth + dp.parens) else 0;
            bracket_depth = if (bracket_depth + dp.brackets > 0) (bracket_depth + dp.brackets) else 0;
            const next_code = peekNextCodeLine(lines, j + 1);
            let pub_line = OwnedBytes.init(alloc);
            pub_line.appendFmt("{s}pub {s}", .{ indent, conv.asSlice() })?;
            const line = maybeAppendSemicolon(alloc, pub_line.asSlice(), paren_depth, bracket_depth, next_code)?;
            const bc = countBraces(line.asSlice());
            brace_depth += bc.opens - bc.closes;
            in_backtick_template = countBackticks(conv.asSlice(), in_backtick_template);
            out.appendFmt("{s}\n", .{line.asSlice()})?;
            i = j + 1;
            continue;
        }

        // 15. `try / catch / finally`
        if (tc_line := tryConvertTryCatch(alloc, trimmed, indent, &todo_count)?) {
            saw_try_catch = true;
            const bc = countBraces(tc_line.asSlice());
            brace_depth += bc.opens - bc.closes;
            out.appendFmt("{s}\n", .{tc_line.asSlice()})?;
            i += 1;
            continue;
        }

        // 15.5 `for (const x of iter)` and C-style `for (init; cond; step)`
        if (std.mem.startsWith(u8, trimmed, "for ") || std.mem.startsWith(u8, trimmed, "for(")) {
            if (fo_line := tryConvertForOfLoop(alloc, trimmed, indent, &todo_count)?) {
                const bc = countBraces(fo_line.asSlice());
                brace_depth += bc.opens - bc.closes;
                out.appendFmt("{s}\n", .{fo_line.asSlice()})?;
                i += 1;
                continue;
            }
            if (cf_line := tryConvertCForLoop(alloc, trimmed, indent, &todo_count)?) {
                let for_line = OwnedBytes.fromSlice(alloc, cf_line.asSlice())?;
                if (nl := std.mem.indexOfScalar(u8, for_line.asSlice(), '\n')) {
                    const first = trimBoth(for_line.asSlice()[0..nl]);
                    if (std.mem.startsWith(u8, first, "let ")) {
                        const rest_let = first[4..];
                        let ve: usize = 0;
                        while (ve < rest_let.len && isPlainIdentByte(rest_let[ve])) : (ve += 1) {}
                        if (ve > 0) {
                            let key = OwnedBytes.init(alloc);
                            key.appendFmt("{d}:{s}", .{ brace_depth, rest_let[0..ve] })?;
                            if (for_init_vars.contains(key.asSlice())) {
                                let repl = OwnedBytes.init(alloc);
                                repl.appendFmt("{s}{s}{s}", .{ indent, rest_let, for_line.asSlice()[nl..] })?;
                                for_line.clear();
                                for_line.appendSlice(repl.asSlice())?;
                            } else {
                                for_init_vars.put(key.asSlice(), true)?;
                            }
                        }
                    }
                }
                const bc = countBraces(for_line.asSlice());
                brace_depth += bc.opens - bc.closes;
                out.appendFmt("{s}\n", .{for_line.asSlice()})?;
                i += 1;
                continue;
            }
        }

        // 15.6 `switch (expr) {` and `case X:` / `default:`
        if ((std.mem.startsWith(u8, trimmed, "switch ") || std.mem.startsWith(u8, trimmed, "switch("))
            && trimmed[trimmed.len - 1] == '{')
        {
            const conv = convertTsExpr(alloc, trimmed, &todo_count)?;
            const bc = countBraces(conv.asSlice());
            brace_depth += bc.opens - bc.closes;
            switch_depths.push(brace_depth)?;
            switch_in_arm.push(false)?;
            out.appendFmt("{s}{s}\n", .{ indent, conv.asSlice() })?;
            i += 1;
            continue;
        }
        if (switch_depths.length() > 0 && brace_depth == switch_depths.items[switch_depths.length() - 1]) {
            const sw_idx = switch_depths.length() - 1;
            if (std.mem.eql(u8, trimmed, "}")) {
                if (switch_in_arm.items[sw_idx]) {
                    out.appendFmt("{s}    }}\n", .{indent})?;
                } else if (!switch_pending.isEmpty()) {
                    const pats = switch_pending.join(alloc, ", ")?;
                    out.appendFmt("{s}    {s} => {{}}\n", .{ indent, pats.asSlice() })?;
                    switch_pending.clear();
                }
                * = switch_depths.pop();
                * = switch_in_arm.pop();
                brace_depth -= 1;
                out.appendFmt("{s}}}\n", .{indent})?;
                i += 1;
                continue;
            }
            if (std.mem.startsWith(u8, trimmed, "case ")) {
                if (switch_in_arm.items[sw_idx]) {
                    out.appendFmt("{s}}},\n", .{indent})?;
                    switch_in_arm.items[sw_idx] = false;
                }
                const rest = trimmed[5..];
                if (colon := std.mem.indexOfScalar(u8, rest, ':')) {
                    const pat = convertTsExpr(alloc, trimBoth(rest[0..colon]), &todo_count)?;
                    const after = trimBoth(rest[colon + 1 ..]);
                    switch_pending.push(pat.asSlice())?;
                    if (after.len > 0) {
                        const pats = switch_pending.join(alloc, ", ")?;
                        switch_pending.clear();
                        const stmt = convertTsExpr(alloc, trimEndChar(after, ';'), &todo_count)?;
                        out.appendFmt("{s}{s} => {{ {s}; }},\n", .{ indent, pats.asSlice(), stmt.asSlice() })?;
                    }
                }
                i += 1;
                continue;
            }
            if (std.mem.startsWith(u8, trimmed, "default:")) {
                if (switch_in_arm.items[sw_idx]) {
                    out.appendFmt("{s}}},\n", .{indent})?;
                    switch_in_arm.items[sw_idx] = false;
                }
                switch_pending.clear();
                const after = trimBoth(trimmed[8..]);
                if (after.len == 0) {
                    out.appendFmt("{s}else => {{\n", .{indent})?;
                    switch_in_arm.items[sw_idx] = true;
                } else {
                    const stmt = convertTsExpr(alloc, trimEndChar(after, ';'), &todo_count)?;
                    out.appendFmt("{s}else => {{ {s}; }},\n", .{ indent, stmt.asSlice() })?;
                }
                i += 1;
                continue;
            }
            if ((std.mem.eql(u8, trimmed, "break") || std.mem.eql(u8, trimmed, "break;")) && switch_in_arm.items[sw_idx]) {
                out.appendFmt("{s}// break;\n", .{indent})?;
                i += 1;
                continue;
            }
            if (!switch_pending.isEmpty()) {
                const pats = switch_pending.join(alloc, ", ")?;
                switch_pending.clear();
                out.appendFmt("{s}{s} => {{\n", .{ indent, pats.asSlice() })?;
                switch_in_arm.items[sw_idx] = true;
            }
        }

        // 16. `throw ...`
        if (std.mem.startsWith(u8, trimmed, "throw ") || std.mem.eql(u8, trimmed, "throw;")) {
            todo_count += 1;
            let pb = countParensBrackets(trimmed);
            let bc = countBraces(trimmed);
            let j = i;
            out.appendFmt("{s}return; // TODO(cap-migrate): throw -> error return ({s})\n", .{ indent, trimmed })?;
            while ((pb.parens > 0 || pb.brackets > 0 || bc.opens > bc.closes) && j + 1 < total) {
                j += 1;
                const nt = trimBoth(lines[j]);
                const dp = countParensBrackets(nt);
                const db = countBraces(nt);
                pb.parens += dp.parens;
                pb.brackets += dp.brackets;
                bc.opens += db.opens;
                bc.closes += db.closes;
                out.appendFmt("{s}// [ts-throw] {s}\n", .{ indent, nt })?;
            }
            i = j + 1;
            continue;
        }

        // 17. Dynamic metaprogramming
        if (isDynamicMetaprogramming(trimmed)) {
            todo_count += 1;
            const bc = countBraces(trimmed);
            if (bc.opens > bc.closes) skip_brace_depth = bc.opens - bc.closes;
            out.appendFmt("{s}// TODO(cap-migrate): dynamic TS metaprogramming not supported in CP: {s}\n", .{ indent, trimmed })?;
            i += 1;
            continue;
        }

        // 17.5 Object literal method shorthand
        if (brace_depth > 0 && !(in_class && brace_depth == class_depth) && !in_interface
            && trimmed[trimmed.len - 1] == '{' && std.mem.indexOfScalar(u8, trimmed, '(') != null)
        {
            if (om := tryConvertObjectMethodShorthand(alloc, trimmed, indent, &todo_count)?) {
                const bc = countBraces(om.asSlice());
                brace_depth += bc.opens - bc.closes;
                out.appendFmt("{s}\n", .{om.asSlice()})?;
                i += 1;
                continue;
            }
        }

        // 17.55 / 17.6 `super(` / `delete `
        if (std.mem.startsWith(u8, trimmed, "super(") || std.mem.startsWith(u8, trimmed, "delete ")) {
            todo_count += 1;
            out.appendFmt("{s}// TODO(cap-migrate): {s}\n", .{ indent, trimmed })?;
            i += 1;
            continue;
        }

        // 18. General statement / expression line
        if (std.mem.startsWith(u8, trimmed, "var ") || std.mem.indexOf(u8, trimmed, " var ") != null) {
            saw_var = true;
        }
        let stmt_src = OwnedBytes.fromSlice(alloc, trimmed)?;
        let j = i;
        while (j + 1 < total) {
            const nt = trimBoth(lines[j + 1]);
            if (std.mem.startsWith(u8, nt, "? ") || std.mem.startsWith(u8, nt, ": ") || hasUnclosedSymbolCall(stmt_src.asSlice())) {
                j += 1;
                stmt_src.appendByte(' ')?;
                stmt_src.appendSlice(nt)?;
            } else {
                break;
            }
        }

        let conv = convertTsExpr(alloc, stmt_src.asSlice(), &todo_count)?;
        if (!has_async_fn && std.mem.indexOf(u8, conv.asSlice(), "await") != null) {
            const stripped = stripAwaitKeyword(alloc, conv.asSlice())?;
            conv.clear();
            conv.appendSlice(stripped.asSlice())?;
        }

        const dp = countParensBrackets(conv.asSlice());
        paren_depth = if (paren_depth + dp.parens > 0) (paren_depth + dp.parens) else 0;
        bracket_depth = if (bracket_depth + dp.brackets > 0) (bracket_depth + dp.brackets) else 0;
        const next_code = peekNextCodeLine(lines, j + 1);

        let ind_conv = OwnedBytes.init(alloc);
        ind_conv.appendFmt("{s}{s}", .{ indent, conv.asSlice() })?;
        const with_cf = wrapSingleLineControlFlow(alloc, ind_conv.asSlice())?;
        const next_in_bt = countBackticks(conv.asSlice(), in_backtick_template);
        let final_line = if (next_in_bt)
            OwnedBytes.fromSlice(alloc, with_cf.asSlice())?
        else
            maybeAppendSemicolon(alloc, with_cf.asSlice(), paren_depth, bracket_depth, next_code)?;

        // Ensure `let x: T = null;` uses optional `T?`
        const tfl = trimStart(final_line.asSlice());
        const fl_lead = final_line.asSlice()[0 .. final_line.length() - tfl.len];
        if (std.mem.startsWith(u8, tfl, "let ") || std.mem.startsWith(u8, tfl, "const ")) {
            const kw_len: usize = if (std.mem.startsWith(u8, tfl, "let ")) 4 else 6;
            const rest_fl = tfl[kw_len..];
            if (eqp := std.mem.indexOfScalar(u8, rest_fl, '=')) {
                const lhs = rest_fl[0..eqp];
                const rhs = rest_fl[eqp + 1 ..];
                const rt = trimBoth(trimEndChar(trimBoth(rhs), ';'));
                if (std.mem.eql(u8, rt, "null")) {
                    if (col := std.mem.indexOfScalar(u8, lhs, ':')) {
                        const tt = trimBoth(lhs[col + 1 ..]);
                        if (tt.len > 0 && tt[tt.len - 1] != '?') {
                            let fix = OwnedBytes.init(alloc);
                            fix.appendFmt("{s}{s}{s}: {s}? ={s}", .{ fl_lead, tfl[0..kw_len], trimEnd(lhs[0..col]), tt, rhs })?;
                            final_line.clear();
                            final_line.appendSlice(fix.asSlice())?;
                        }
                    }
                }
            }
        }

        // Downgrade `const x = {}` / `const x = []` / `const x = Uint8Array.init(...)` to `let`
        const tfl2 = trimStart(final_line.asSlice());
        if (std.mem.startsWith(u8, tfl2, "const ")) {
            const after_c = tfl2[6..];
            if (eqp := std.mem.indexOfScalar(u8, after_c, '=')) {
                const rt = trimStart(after_c[eqp + 1 ..]);
                if (std.mem.startsWith(u8, rt, "{")
                    || std.mem.startsWith(u8, rt, "[")
                    || std.mem.startsWith(u8, rt, "Map<")
                    || std.mem.startsWith(u8, rt, "Uint8Array.init(")
                    || std.mem.startsWith(u8, rt, "Array.init("))
                {
                    const lead2 = final_line.asSlice()[0 .. final_line.length() - tfl2.len];
                    let fix = OwnedBytes.init(alloc);
                    fix.appendFmt("{s}let {s}", .{ lead2, after_c })?;
                    final_line.clear();
                    final_line.appendSlice(fix.asSlice())?;
                }
            }
        }

        const mapped_all = std.mem.indexOf(u8, stmt_src.asSlice(), "Promise.all(") != null && std.mem.indexOf(u8, conv.asSlice(), "joinAll(") != null;
        const mapped_race = std.mem.indexOf(u8, stmt_src.asSlice(), "Promise.race(") != null && std.mem.indexOf(u8, conv.asSlice(), "race(") != null;
        if (mapped_all || mapped_race) {
            saw_promise_combinator = true;
            if (std.mem.indexOf(u8, final_line.asSlice(), "//") == null) {
                if (mapped_all && mapped_race) final_line.appendSlice(" // migrated: Promise.all/race -> joinAll/race")?;
                else if (mapped_all) final_line.appendSlice(" // migrated: Promise.all -> joinAll")?;
                else final_line.appendSlice(" // migrated: Promise.race -> race")?;
            }
        }

        if (in_constructor) {
            const rep = replaceOutsideStrings(alloc, final_line.asSlice(), "_.", "self_val.")?;
            final_line.clear();
            const ft = trimBoth(rep.asSlice());
            if (std.mem.eql(u8, ft, "return;") || std.mem.eql(u8, ft, "return _;")) {
                final_line.appendFmt("{s}return self_val;", .{indent})?;
            } else {
                final_line.appendSlice(rep.asSlice())?;
            }
        }

        const bc = countBraces(final_line.asSlice());
        brace_depth += bc.opens - bc.closes;
        if (brace_depth < 0) brace_depth = 0;
        in_backtick_template = next_in_bt;
        out.appendFmt("{s}\n", .{final_line.asSlice()})?;
        i = j + 1;
    }

    while (brace_depth > 0) {
        out.appendSlice("} // [cap-migrate] auto-closed brace\n")?;
        brace_depth -= 1;
    }

    // Wrap multi-line braceless control-flow statements
    const wrapped_cf = wrapMultilineBracelessControlFlow(alloc, out.asSlice())?;
    out.clear();
    out.appendSlice(wrapped_cf.asSlice())?;

    // Lower TS test files to `cap:test`
    if (isTsTestFile(rel_path, source)) {
        const lowered = lowerTsTestToCapTest(alloc, out.asSlice())?;
        out.clear();
        out.appendSlice(lowered.asSlice())?;
        opt_notes.push("Lower TS test suite (describe/test/expect/async) to CP `cap:test`")?;
    }

    // Self-verify transpiled CP output with self-hosted `cpc_cp` Parser
    if (!cpSnippetParsesOk(alloc, out.asSlice())?) {
        const repaired = repairTsOutputByBlocks(alloc, out.asSlice(), &todo_count)?;
        out.clear();
        out.appendSlice(repaired.asSlice())?;
    }

    // Record CP migration optimization notes & structured concurrency helpers
    if (saw_interface) opt_notes.push("Lower interface dynamic dispatch to stack-layout struct")?;
    if (saw_var) opt_notes.push("Replace `var` with block-scoped mutable `let`")?;
    if (saw_arrow_to_fn) opt_notes.push("Hoist top-level arrow functions to static zero-closure `fn`")?;
    if (saw_mut_self) opt_notes.push("Infer field mutations and inject mutable receiver `*_`")?;
    if (saw_try_catch) opt_notes.push("Convert `try/catch` to CP error propagation TODO markers")?;
    if (saw_complex_type) opt_notes.push("Degrade complex TS conditional/mapped types to safe aliases")?;
    if (saw_promise_combinator) {
        let helpers = OwnedBytes.init(alloc);
        if (std.mem.indexOf(u8, out.asSlice(), "joinAll(") != null && std.mem.indexOf(u8, out.asSlice(), "fn joinAll(") == null) {
            helpers.appendSlice("fn joinAll<T>(items: T): T { return items; }\n")?;
        }
        if (std.mem.indexOf(u8, out.asSlice(), "race(") != null && std.mem.indexOf(u8, out.asSlice(), "fn race(") == null) {
            helpers.appendSlice("fn race<T>(items: T): T { return items; }\n")?;
        }
        if (!helpers.isEmpty()) {
            const with_h = insertAfterBanner(alloc, out.asSlice(), helpers.asSlice())?;
            out.clear();
            out.appendSlice(with_h.asSlice())?;
        }
        opt_notes.push("Map `Promise.all`/`Promise.race` to CP `joinAll`/`race`")?;
    }

    // Promote mutated `const` bindings to `let`
    const promoted = promoteMutatedConsts(alloc, out.asSlice())?;
    const final_utf8 = unmaskNonAsciiUtf8(alloc, promoted.asSlice(), &mr.runs)?;

    return TsTranspileResult{
        cp_code: final_utf8,
        todo_count: todo_count,
        opt_notes: opt_notes,
    };
}

/// Top-level convenience entry point: migrate a TypeScript source string into CP source bytes.
pub fn migrateTsSource(alloc: std.mem.Allocator, src: []const u8): RaiiColError!OwnedBytes {
    const res = transpileTsToCp(alloc, src, "input.ts")?;
    return OwnedBytes.fromSlice(alloc, res.cp_code.asSlice());
}
