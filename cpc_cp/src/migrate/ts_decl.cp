// cpc_cp/src/migrate/ts_decl.cp
// TypeScript -> CP declaration lowering:
// imports/exports, parameter lists & destructured parameter bindings, functions,
// top-level arrow functions, class members/constructors/getters/setters, fields,
// and transitive intra-class mutating method call-graph analysis (`*_` inference).
// 100% Safe CP (Strict-RAII, zero `var`, zero `zig{}`, zero manual allocators).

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
    trimStartStr,
    trimEndChar,
    isAllPlainIdent,
    splitLines,
    splitInlineComment,
    countBraces,
    replaceOutsideStrings,
    splitTopLevel,
    findMatchingDelim,
    extractQuotedSpecifier,
    simplifyTsGenerics,
    mapTsType,
    cleanMappedType,
    defaultValueForCpType,
    formatReturnType,
    rewriteTsImportSource,
} from "./ts_util.cp";
import { convertTsExpr } from "./ts_expr.cp";

pub struct TsParamsResult {
    pub params: TsStrList,
    pub ctor_field_names: TsStrList,
    pub ctor_field_types: TsStrList,

    ~init() {
        _.params.~init();
        _.ctor_field_names.~init();
        _.ctor_field_types.~init();
    }
}

pub struct MethodSigInfo {
    pub name: OwnedBytes,
    pub is_setter: bool = false,

    ~init() {
        _.name.~init();
    }
}

pub struct ClassMemberResult {
    pub line: OwnedBytes,
    pub ctor_field_names: TsStrList,
    pub ctor_field_types: TsStrList,

    ~init() {
        _.line.~init();
        _.ctor_field_names.~init();
        _.ctor_field_types.~init();
    }
}

struct CallEdge {
    pub caller_idx: usize = 0,
    pub callee_idx: usize = 0,
}

// ============================================================================
// Import / Export Rewriter
// ============================================================================

/// Convert a complete TS import/export-from statement to CP syntax.
pub fn convertImportExport(alloc: std.mem.Allocator, stmt: []const u8): RaiiColError!OwnedBytes {
    const trimmed = trimBoth(trimEndChar(trimBoth(stmt), ';'));
    const is_import = std.mem.startsWith(u8, trimmed, "import ");
    const is_export = std.mem.startsWith(u8, trimmed, "export ");
    const is_type_only = std.mem.startsWith(u8, trimmed, "import type ") || std.mem.startsWith(u8, trimmed, "export type ");

    if (from_pos := std.mem.lastIndexOf(u8, trimmed, " from ")) {
        const head = trimBoth(trimmed[0..from_pos]);
        const tail = trimBoth(trimmed[from_pos + 6 ..]);
        if (spec := extractQuotedSpecifier(tail)) {
            const rewritten = rewriteTsImportSource(alloc, spec.text)?;
            const rw = rewritten.asSlice();
            if (is_type_only) {
                let clean_head = OwnedBytes.init(alloc);
                if (std.mem.startsWith(u8, head, "import type ")) {
                    clean_head.appendSlice("import ")?;
                    clean_head.appendSlice(head[12..])?;
                } else if (std.mem.startsWith(u8, head, "export type ")) {
                    clean_head.appendSlice("export ")?;
                    clean_head.appendSlice(head[12..])?;
                } else {
                    clean_head.appendSlice(head)?;
                }
                const ch = clean_head.asSlice();
                const is_known = std.mem.startsWith(u8, rw, "cap:")
                    || std.mem.startsWith(u8, rw, "@cap/")
                    || std.mem.startsWith(u8, rw, "./")
                    || std.mem.startsWith(u8, rw, "../");
                if (is_import && is_known) {
                    let out = OwnedBytes.init(alloc);
                    out.appendFmt("{s} from \"{s}\";", .{ ch, rw })?;
                    return out;
                }
                let out = OwnedBytes.init(alloc);
                out.appendFmt("// [cap-migrate] {s} from \"{s}\";", .{ ch, rw })?;
                if (is_import) {
                    if (lb := std.mem.indexOfScalar(u8, ch, '{')) {
                        if (rb := std.mem.lastIndexOfScalar(u8, ch, '}')) {
                            if (rb > lb) {
                                const items = splitTopLevel(alloc, ch[lb + 1 .. rb], ',')?;
                                let ii: usize = 0;
                                while (ii < items.count()) : (ii += 1) {
                                    const t = trimBoth(items.get(ii));
                                    if (t.len == 0) continue;
                                    let local = t;
                                    if (as_p := std.mem.indexOf(u8, t, " as ")) local = trimBoth(t[as_p + 4 ..]);
                                    if (isAllPlainIdent(local)) {
                                        out.appendFmt("\ntype {s} = []const u8;", .{local})?;
                                    }
                                }
                            }
                        }
                    }
                }
                return out;
            }

            // Strip inline `type ` modifiers inside `{ a, type b }`
            let clean_head = OwnedBytes.init(alloc);
            if (lb := std.mem.indexOfScalar(u8, head, '{')) {
                if (rb := std.mem.lastIndexOfScalar(u8, head, '}')) {
                    if (rb > lb) {
                        const raw_items = splitTopLevel(alloc, head[lb + 1 .. rb], ',')?;
                        let cleaned = TsStrList.init(alloc);
                        let ii: usize = 0;
                        while (ii < raw_items.count()) : (ii += 1) {
                            let s = trimBoth(raw_items.get(ii));
                            if (s.len == 0) continue;
                            if (std.mem.startsWith(u8, s, "type ")) s = trimBoth(s[5..]);
                            if (s.len > 0) cleaned.push(s)?;
                        }
                        const joined = cleaned.join(alloc, ", ")?;
                        clean_head.appendFmt("{s}{{ {s} }}{s}", .{ head[0..lb], joined.asSlice(), head[rb + 1 ..] })?;
                    } else {
                        clean_head.appendSlice(head)?;
                    }
                } else {
                    clean_head.appendSlice(head)?;
                }
            } else {
                clean_head.appendSlice(head)?;
            }

            let out = OwnedBytes.init(alloc);
            out.appendFmt("{s} from \"{s}\";", .{ clean_head.asSlice(), rw })?;
            return out;
        }
    }

    if (is_import) {
        if (spec := extractQuotedSpecifier(trimmed)) {
            const rewritten = rewriteTsImportSource(alloc, spec.text)?;
            let out = OwnedBytes.init(alloc);
            out.appendFmt("// [cap-migrate] side-effect import \"{s}\";", .{rewritten.asSlice()})?;
            return out;
        }
    }
    if (is_export) {
        let out = OwnedBytes.init(alloc);
        out.appendFmt("{s};", .{trimmed})?;
        return out;
    }
    let out = OwnedBytes.init(alloc);
    out.appendFmt("// [cap-migrate] {s}", .{trimmed})?;
    return out;
}

// ============================================================================
// Parameter & Destructured Binding Converters
// ============================================================================

pub fn extractDestructuredParamBinds(alloc: std.mem.Allocator, params_raw: []const u8): RaiiColError!TsStrList {
    let binds = TsStrList.init(alloc);
    const parts = splitTopLevel(alloc, params_raw, ',')?;
    let param_idx: usize = 0;
    let pi: usize = 0;
    while (pi < parts.count()) : (pi += 1) {
        let p = trimBoth(parts.get(pi));
        if (p.len == 0) continue;
        while (true) {
            if (std.mem.startsWith(u8, p, "public ")) p = trimBoth(p[7..]);
            else if (std.mem.startsWith(u8, p, "private ")) p = trimBoth(p[8..]);
            else if (std.mem.startsWith(u8, p, "protected ")) p = trimBoth(p[10..]);
            else if (std.mem.startsWith(u8, p, "readonly ")) p = trimBoth(p[9..]);
            else break;
        }
        p = trimBoth(trimStartStr(p, "..."));

        if (p.len > 0 && p[0] == '[') {
            if (close_b := findMatchingDelim(p, 0, '[', ']')) {
                const items = splitTopLevel(alloc, p[1..close_b], ',')?;
                let el_idx: usize = 0;
                while (el_idx < items.count()) : (el_idx += 1) {
                    const it = trimBoth(trimStartStr(trimBoth(items.get(el_idx)), "..."));
                    const vname = trimBoth(it[0 .. (std.mem.indexOfScalar(u8, it, '=') ?? it.len)]);
                    if (vname.len > 0 && !std.mem.eql(u8, vname, "_") && isAllPlainIdent(vname)) {
                        let line = OwnedBytes.init(alloc);
                        line.appendFmt("const {s} = _param_{d}[{d}];", .{ vname, param_idx, el_idx })?;
                        binds.push(line.asSlice())?;
                    }
                }
            }
            param_idx += 1;
            continue;
        }
        if (p.len > 0 && p[0] == '{') {
            if (close_c := findMatchingDelim(p, 0, '{', '}')) {
                const items = splitTopLevel(alloc, p[1..close_c], ',')?;
                let ii: usize = 0;
                while (ii < items.count()) : (ii += 1) {
                    const it = trimBoth(items.get(ii));
                    if (it.len == 0) continue;
                    if (std.mem.startsWith(u8, it, "...")) {
                        const rn = trimBoth(it[3..]);
                        if (isAllPlainIdent(rn)) {
                            let line = OwnedBytes.init(alloc);
                            line.appendFmt("const {s} = _param_{d};", .{ rn, param_idx })?;
                            binds.push(line.asSlice())?;
                        }
                        continue;
                    }
                    const no_def = trimBoth(it[0 .. (std.mem.indexOfScalar(u8, it, '=') ?? it.len)]);
                    let key = no_def;
                    let local = no_def;
                    if (col := std.mem.indexOfScalar(u8, no_def, ':')) {
                        key = trimBoth(no_def[0..col]);
                        const rhs = trimBoth(no_def[col + 1 ..]);
                        local = trimBoth(rhs[0 .. (std.mem.indexOfScalar(u8, rhs, '=') ?? rhs.len)]);
                    }
                    if (key.len > 0 && local.len > 0 && !std.mem.eql(u8, local, "_") && isAllPlainIdent(local)) {
                        let line = OwnedBytes.init(alloc);
                        line.appendFmt("const {s} = _param_{d}.{s};", .{ local, param_idx, key })?;
                        binds.push(line.asSlice())?;
                    }
                }
            }
            param_idx += 1;
            continue;
        }
        const cpos = std.mem.indexOfScalar(u8, p, ':') ?? p.len;
        const head0 = p[0..cpos];
        const epos = std.mem.indexOfScalar(u8, head0, '=') ?? head0.len;
        const raw_name = trimBoth(trimEndChar(trimBoth(head0[0..epos]), '?'));
        if (raw_name.len > 0 && !std.mem.eql(u8, raw_name, "this")) {
            param_idx += 1;
        }
    }
    return binds;
}

fn findTopLevelAssignEq(s: []const u8): usize? {
    let qs = QuoteState{};
    let dp: i32 = 0;
    let db: i32 = 0;
    let dc: i32 = 0;
    let da: i32 = 0;
    let k: usize = 0;
    while (k < s.len) {
        if (next_k := qs.stepSkip(s, k)) { k = next_k; continue; }
        const c = s[k];
        if (c == '(') dp += 1;
        else if (c == ')') dp -= 1;
        else if (c == '[') db += 1;
        else if (c == ']') db -= 1;
        else if (c == '{') dc += 1;
        else if (c == '}') dc -= 1;
        else if (c == '<') da += 1;
        else if (c == '>' && da > 0) da -= 1;
        else if (c == '=' && dp == 0 && db == 0 && dc == 0 && da == 0) {
            const nxt: u8 = if (k + 1 < s.len) s[k + 1] else 0;
            const prv: u8 = if (k > 0) s[k - 1] else 0;
            if (nxt != '>' && nxt != '=' && prv != '=' && prv != '!' && prv != '<' && prv != '>') {
                return k;
            }
        }
        k += 1;
    }
    return null;
}

pub fn convertTsParams(
    alloc: std.mem.Allocator,
    params_raw: []const u8,
    collect_ctor_fields: bool,
    todo_count: *usize,
): RaiiColError!TsParamsResult {
    let out_params = TsStrList.init(alloc);
    let ctor_names = TsStrList.init(alloc);
    let ctor_types = TsStrList.init(alloc);
    const parts = splitTopLevel(alloc, params_raw, ',')?;

    let pi: usize = 0;
    while (pi < parts.count()) : (pi += 1) {
        let p = trimBoth(parts.get(pi));
        if (p.len == 0) continue;
        let is_ctor_prop = false;
        while (true) {
            if (std.mem.startsWith(u8, p, "public ")) { is_ctor_prop = true; p = trimBoth(p[7..]); }
            else if (std.mem.startsWith(u8, p, "private ")) { is_ctor_prop = true; p = trimBoth(p[8..]); }
            else if (std.mem.startsWith(u8, p, "protected ")) { is_ctor_prop = true; p = trimBoth(p[10..]); }
            else if (std.mem.startsWith(u8, p, "readonly ")) { is_ctor_prop = true; p = trimBoth(p[9..]); }
            else break;
        }
        p = trimBoth(trimStartStr(p, "..."));
        if (p.len > 0 && (p[0] == '{' || p[0] == '[')) {
            todo_count.* += 1;
            let entry = OwnedBytes.init(alloc);
            entry.appendFmt("_param_{d}: auto", .{out_params.count()})?;
            out_params.push(entry.asSlice())?;
            continue;
        }

        let has_default = false;
        let default_val: []const u8 = "";
        let head = p;
        if (ep := findTopLevelAssignEq(p)) {
            has_default = true;
            default_val = trimBoth(p[ep + 1 ..]);
            head = trimBoth(p[0..ep]);
        }

        let raw_name = head;
        let has_ty = false;
        let raw_ty: []const u8 = "";
        if (colon := std.mem.indexOfScalar(u8, head, ':')) {
            raw_name = trimBoth(head[0..colon]);
            has_ty = true;
            raw_ty = trimBoth(head[colon + 1 ..]);
        }

        const is_optional = raw_name.len > 0 && raw_name[raw_name.len - 1] == '?';
        let name = trimBoth(trimEndChar(raw_name, '?'));
        if (name.len == 0 || std.mem.eql(u8, name, "this")) continue;
        if (std.mem.eql(u8, name, "_")) name = "_unused";

        let cp_ty = OwnedBytes.init(alloc);
        if (has_ty) {
            const mapped = mapTsType(alloc, raw_ty, todo_count)?;
            cp_ty.appendSlice(cleanMappedType(mapped.asSlice()))?;
        } else {
            cp_ty.appendSlice("auto")?;
        }
        const ty_s = cp_ty.asSlice();
        if (is_optional && !std.mem.eql(u8, ty_s, "auto") && (ty_s.len == 0 || ty_s[ty_s.len - 1] != '?')) {
            cp_ty.appendByte('?')?;
        }

        if (collect_ctor_fields && is_ctor_prop) {
            ctor_names.push(name)?;
            if (std.mem.eql(u8, cp_ty.asSlice(), "auto")) ctor_types.push("string")?;
            else ctor_types.push(cp_ty.asSlice())?;
        }

        let entry = OwnedBytes.init(alloc);
        if (has_default) {
            const clean_def = convertTsExpr(alloc, default_val, todo_count)?;
            entry.appendFmt("{s}: {s} = {s}", .{ name, cp_ty.asSlice(), clean_def.asSlice() })?;
        } else if (is_optional && cp_ty.length() > 0 && cp_ty.asSlice()[cp_ty.length() - 1] == '?') {
            entry.appendFmt("{s}: {s} = null", .{ name, cp_ty.asSlice() })?;
        } else {
            entry.appendFmt("{s}: {s}", .{ name, cp_ty.asSlice() })?;
        }
        out_params.push(entry.asSlice())?;
    }

    return TsParamsResult{
        params: out_params,
        ctor_field_names: ctor_names,
        ctor_field_types: ctor_types,
    };
}

// ============================================================================
// Class Mutating-Method Call Graph & Member Lowering
// ============================================================================

/// Check if a method body mutates `this.<field>` / `_.<field>` or calls mutating array/map methods.
pub fn methodBodyMutatesSelf(lines: []const []const u8, start_line: usize): bool {
    let depth: i32 = 0;
    let started = false;
    let li = start_line;
    const prefixes: [2][]const u8 = .{ "this.", "_." };
    const mut_methods: [11][]const u8 = .{
        "push", "pop", "shift", "unshift", "splice", "sort", "reverse", "set", "delete", "clear", "add",
    };

    while (li < lines.len) : (li += 1) {
        const sp = splitInlineComment(lines[li]);
        const code = sp.code;
        const bc = countBraces(code);
        if (bc.opens > 0) started = true;

        let pi: usize = 0;
        while (pi < prefixes.len) : (pi += 1) {
            const pfx = prefixes[pi];
            let search_from: usize = 0;
            while (search_from < code.len) {
                const pos_opt = std.mem.indexOfPos(u8, code, search_from, pfx);
                if (pos_opt == null) break;
                const abs = pos_opt.? + pfx.len;
                const rest = code[abs..];
                let k: usize = 0;
                while (k < rest.len
                    && (isIdentByte(rest[k]) || rest[k] == '#' || rest[k] == '.' || rest[k] == '[' || rest[k] == ']'))
                : (k += 1) {}
                const chain = rest[0..k];
                const after = trimStart(rest[k..]);
                if ((std.mem.startsWith(u8, after, "=") && !std.mem.startsWith(u8, after, "=="))
                    || std.mem.startsWith(u8, after, "+=")
                    || std.mem.startsWith(u8, after, "-=")
                    || std.mem.startsWith(u8, after, "*=")
                    || std.mem.startsWith(u8, after, "/=")
                    || std.mem.startsWith(u8, after, "|=")
                    || std.mem.startsWith(u8, after, "&=")
                    || std.mem.startsWith(u8, after, "??=")
                    || std.mem.startsWith(u8, after, "++")
                    || std.mem.startsWith(u8, after, "--"))
                {
                    return true;
                }
                if (after.len > 0 && after[0] == '(') {
                    if (dot_pos := std.mem.lastIndexOfScalar(u8, chain, '.')) {
                        const mm = chain[dot_pos + 1 ..];
                        let mi: usize = 0;
                        while (mi < mut_methods.len) : (mi += 1) {
                            if (std.mem.eql(u8, mm, mut_methods[mi])) return true;
                        }
                    }
                }
                search_from = abs;
            }
        }
        depth += bc.opens - bc.closes;
        if (started && depth <= 0) break;
    }
    return false;
}

/// Extract `(method_name, is_setter)` from an instance method/getter/setter signature.
pub fn extractClassMethodSigInfo(alloc: std.mem.Allocator, trimmed: []const u8): RaiiColError!(MethodSigInfo?) {
    let rest = trimmed;
    let is_static = false;
    while (true) {
        if (std.mem.startsWith(u8, rest, "public ")) rest = trimBoth(rest[7..]);
        else if (std.mem.startsWith(u8, rest, "private ")) rest = trimBoth(rest[8..]);
        else if (std.mem.startsWith(u8, rest, "protected ")) rest = trimBoth(rest[10..]);
        else if (std.mem.startsWith(u8, rest, "static ")) { is_static = true; rest = trimBoth(rest[7..]); }
        else if (std.mem.startsWith(u8, rest, "async ")) rest = trimBoth(rest[6..]);
        else if (std.mem.startsWith(u8, rest, "override ")) rest = trimBoth(rest[9..]);
        else if (std.mem.startsWith(u8, rest, "abstract ")) rest = trimBoth(rest[9..]);
        else if (std.mem.startsWith(u8, rest, "readonly ")) rest = trimBoth(rest[9..]);
        else break;
    }
    if (is_static || std.mem.startsWith(u8, rest, "constructor")) return null;

    let acc_pfx: []const u8 = "";
    if (std.mem.startsWith(u8, rest, "get ") && std.mem.indexOfScalar(u8, rest, '(') != null) {
        acc_pfx = "get_";
        rest = trimBoth(rest[4..]);
    } else if (std.mem.startsWith(u8, rest, "set ") && std.mem.indexOfScalar(u8, rest, '(') != null) {
        acc_pfx = "set_";
        rest = trimBoth(rest[4..]);
    }
    let priv_pfx: []const u8 = "";
    let ident_rest = rest;
    if (rest.len > 0 && rest[0] == '#') {
        priv_pfx = "_priv_";
        ident_rest = rest[1..];
    }
    let name_end: usize = 0;
    while (name_end < ident_rest.len && isPlainIdentByte(ident_rest[name_end])) : (name_end += 1) {}
    if (name_end == 0) return null;
    const mname = ident_rest[0..name_end];
    const skip_kws: [9][]const u8 = .{ "if", "for", "while", "switch", "catch", "return", "const", "let", "var" };
    let ki: usize = 0;
    while (ki < skip_kws.len) : (ki += 1) {
        if (std.mem.eql(u8, mname, skip_kws[ki])) return null;
    }
    let after_gen = trimBoth(ident_rest[name_end..]);
    if (after_gen.len > 0 && after_gen[0] == '<') {
        const gt_opt = findMatchingDelim(after_gen, 0, '<', '>');
        if (gt_opt == null) return null;
        after_gen = trimBoth(after_gen[gt_opt.? + 1 ..]);
    }
    if (after_gen.len == 0 || after_gen[0] != '(') return null;
    const rp_opt = findMatchingDelim(after_gen, 0, '(', ')');
    if (rp_opt == null) return null;
    if (std.mem.indexOfScalar(u8, after_gen[rp_opt.? + 1 ..], '{') == null) return null;

    let full = OwnedBytes.init(alloc);
    full.appendFmt("{s}{s}{s}", .{ acc_pfx, priv_pfx, mname })?;
    return MethodSigInfo{ name: full, is_setter: std.mem.eql(u8, acc_pfx, "set_") };
}

/// Compute transitive closure of class instance methods that mutate `this`/`_` into `mutating`.
pub fn collectClassMutatingMethods(
    alloc: std.mem.Allocator,
    lines: []const []const u8,
    class_body_start: usize,
    mutating: *ManagedStringMap<bool>,
): RaiiColError!void {
    mutating.clearRetainingCapacity();
    let callers = TsStrList.init(alloc);
    let callees = TsStrList.init(alloc);
    let edges = ManagedVec<CallEdge>.init(alloc);

    let rel_depth: i32 = 1;
    let k = class_body_start;
    const prefixes: [2][]const u8 = .{ "this.", "_." };

    while (k < lines.len && rel_depth > 0) {
        const trimmed = trimBoth(lines[k]);
        if (rel_depth == 1) {
            if (std.mem.eql(u8, trimmed, "}") || std.mem.eql(u8, trimmed, "};")) break;
            if (trimmed.len == 0 || std.mem.startsWith(u8, trimmed, "//") || std.mem.startsWith(u8, trimmed, "/*") || trimmed[0] == '*') {
                k += 1;
                continue;
            }
            let sig = OwnedBytes.fromSlice(alloc, trimmed)?;
            let j = k;
            if (std.mem.indexOfScalar(u8, sig.asSlice(), '(') != null
                && std.mem.indexOfScalar(u8, sig.asSlice(), '{') == null
                && !std.mem.endsWith(u8, sig.asSlice(), ";"))
            {
                while (j + 1 < lines.len
                    && std.mem.indexOfScalar(u8, sig.asSlice(), '{') == null
                    && !std.mem.endsWith(u8, sig.asSlice(), ";"))
                {
                    j += 1;
                    sig.appendByte(' ')?;
                    sig.appendSlice(trimBoth(lines[j]))?;
                }
            }

            if (info := extractClassMethodSigInfo(alloc, sig.asSlice())?) {
                const mname = info.name.asSlice();
                if (info.is_setter || methodBodyMutatesSelf(lines, j)) {
                    mutating.put(mname, true)?;
                }
                const caller_idx = callers.count();
                callers.push(mname)?;

                let body_depth: i32 = 0;
                let started = false;
                let b_idx = j;
                while (b_idx < lines.len) {
                    const sp = splitInlineComment(lines[b_idx]);
                    const code = sp.code;
                    let pi: usize = 0;
                    while (pi < prefixes.len) : (pi += 1) {
                        let search_from: usize = 0;
                        while (search_from < code.len) {
                            const pos_opt = std.mem.indexOfPos(u8, code, search_from, prefixes[pi]);
                            if (pos_opt == null) break;
                            const abs = pos_opt.? + prefixes[pi].len;
                            const rest = code[abs..];
                            let c_end: usize = 0;
                            while (c_end < rest.len && (isIdentByte(rest[c_end]) || rest[c_end] == '#')) : (c_end += 1) {}
                            if (c_end > 0) {
                                const callee = rest[0..c_end];
                                let after = trimStart(rest[c_end..]);
                                if (after.len > 0 && after[0] == '<') {
                                    if (gt := findMatchingDelim(after, 0, '<', '>')) after = trimStart(after[gt + 1 ..]);
                                }
                                if (after.len > 0 && after[0] == '(') {
                                    let norm_c = OwnedBytes.init(alloc);
                                    if (callee[0] == '#') norm_c.appendFmt("_priv_{s}", .{callee[1..]})?;
                                    else norm_c.appendSlice(callee)?;
                                    const callee_idx = callees.count();
                                    callees.push(norm_c.asSlice())?;
                                    edges.push(CallEdge{ caller_idx: caller_idx, callee_idx: callee_idx })?;
                                }
                            }
                            search_from = abs;
                        }
                    }
                    const bc = countBraces(code);
                    if (bc.opens > 0) started = true;
                    body_depth += bc.opens - bc.closes;
                    b_idx += 1;
                    if (started && body_depth <= 0) break;
                }
                k = b_idx;
                continue;
            } else {
                const bc = countBraces(sig.asSlice());
                rel_depth += bc.opens - bc.closes;
                k = j + 1;
                continue;
            }
        } else {
            const sp = splitInlineComment(lines[k]);
            const bc = countBraces(sp.code);
            rel_depth += bc.opens - bc.closes;
            k += 1;
        }
    }

    let changed = true;
    while (changed) {
        changed = false;
        let ei: usize = 0;
        while (ei < edges.length()) : (ei += 1) {
            const e = edges.items[ei];
            const caller = callers.get(e.caller_idx);
            const callee = callees.get(e.callee_idx);
            if (!mutating.contains(caller) && mutating.contains(callee)) {
                mutating.put(caller, true)?;
                changed = true;
            }
        }
    }
}

// ============================================================================
// Function, Top-Level Arrow, Class Member & Field Converters
// ============================================================================

pub fn tryConvertFunctionDecl(
    alloc: std.mem.Allocator,
    trimmed: []const u8,
    indent: []const u8,
    todo_count: *usize,
): RaiiColError!(OwnedBytes?) {
    let rest = trimmed;
    let is_pub = false;
    if (std.mem.startsWith(u8, rest, "export default ")) { is_pub = true; rest = trimBoth(rest[15..]); }
    else if (std.mem.startsWith(u8, rest, "export ")) { is_pub = true; rest = trimBoth(rest[7..]); }

    let is_async = false;
    if (std.mem.startsWith(u8, rest, "async ")) { is_async = true; rest = trimBoth(rest[6..]); }
    if (!std.mem.startsWith(u8, rest, "function ")) return null;
    rest = trimBoth(rest[9..]);
    if (rest.len > 0 && rest[0] == '*') rest = trimBoth(rest[1..]);

    let name_end: usize = 0;
    while (name_end < rest.len && isPlainIdentByte(rest[name_end])) : (name_end += 1) {}
    if (name_end == 0) return null;
    const fname = rest[0..name_end];
    const after_name = trimBoth(rest[name_end..]);

    let generics = OwnedBytes.init(alloc);
    let after_gen = after_name;
    if (after_name.len > 0 && after_name[0] == '<') {
        if (gt := findMatchingDelim(after_name, 0, '<', '>')) {
            const g = simplifyTsGenerics(alloc, after_name[0 .. gt + 1])?;
            generics.appendSlice(g.asSlice())?;
            after_gen = trimBoth(after_name[gt + 1 ..]);
        }
    }
    if (after_gen.len == 0 || after_gen[0] != '(') return null;
    const rp_opt = findMatchingDelim(after_gen, 0, '(', ')');
    if (rp_opt == null) return null;
    const rp = rp_opt.?;
    const params_raw = after_gen[1..rp];
    const after_params = trimBoth(after_gen[rp + 1 ..]);

    const pr = convertTsParams(alloc, params_raw, false, todo_count)?;
    const pjoined = pr.params.join(alloc, ", ")?;

    // Find body `{` at depth 0
    let body_lbrace: usize? = null;
    let da: i32 = 0;
    let dp: i32 = 0;
    let db: i32 = 0;
    let idx: usize = 0;
    while (idx < after_params.len) : (idx += 1) {
        const ch = after_params[idx];
        if (ch == '<') da += 1;
        else if (ch == '>' && da > 0) da -= 1;
        else if (ch == '(') dp += 1;
        else if (ch == ')' && dp > 0) dp -= 1;
        else if (ch == '[') db += 1;
        else if (ch == ']' && db > 0) db -= 1;
        else if (ch == '{' && da == 0 && dp == 0 && db == 0) { body_lbrace = idx; break; }
    }

    let ret_str = OwnedBytes.init(alloc);
    let body_tail: []const u8 = "";
    if (lb := body_lbrace) {
        const before_b = trimBoth(after_params[0..lb]);
        if (before_b.len > 0 && before_b[0] == ':') {
            const r = formatReturnType(alloc, trimBoth(before_b[1..]), true, todo_count)?;
            ret_str.appendSlice(r.asSlice())?;
        }
        body_tail = after_params[lb..];
    } else if (after_params.len > 0 && after_params[0] == ':') {
        const r = formatReturnType(alloc, trimBoth(after_params[1..]), true, todo_count)?;
        ret_str.appendSlice(r.asSlice())?;
    }

    const pub_kw: []const u8 = if (is_pub) "pub " else "";
    const async_kw: []const u8 = if (is_async) "async " else "";
    const binds = extractDestructuredParamBinds(alloc, params_raw)?;

    let out = OwnedBytes.init(alloc);
    out.appendFmt("{s}{s}{s}fn {s}{s}({s}){s}", .{
        indent, pub_kw, async_kw, fname, generics.asSlice(), pjoined.asSlice(), ret_str.asSlice(),
    })?;
    if (body_tail.len > 0) {
        const conv_tail = convertTsExpr(alloc, body_tail, todo_count)?;
        const ct = conv_tail.asSlice();
        if (!binds.isEmpty() && ct.len > 0 && ct[0] == '{') {
            const bj = binds.join(alloc, " ")?;
            out.appendFmt(" {{ {s} {s}", .{ bj.asSlice(), ct[1..] })?;
        } else {
            out.appendFmt(" {s}", .{ct})?;
        }
    }
    return out;
}

pub fn tryConvertTopLevelArrowFn(
    alloc: std.mem.Allocator,
    trimmed: []const u8,
    indent: []const u8,
    todo_count: *usize,
): RaiiColError!(OwnedBytes?) {
    let rest = trimmed;
    let is_pub = false;
    if (std.mem.startsWith(u8, rest, "export ")) { is_pub = true; rest = trimBoth(rest[7..]); }
    if (std.mem.startsWith(u8, rest, "const ")) rest = trimBoth(rest[6..]);
    else if (std.mem.startsWith(u8, rest, "let ")) rest = trimBoth(rest[4..]);
    else return null;

    const eq_opt = std.mem.indexOfScalar(u8, rest, '=');
    if (eq_opt == null) return null;
    const eq_pos = eq_opt.?;
    if (eq_pos + 1 < rest.len && rest[eq_pos + 1] == '=') return null;

    const lhs = trimBoth(rest[0..eq_pos]);
    const fname = trimBoth(lhs[0 .. (std.mem.indexOfScalar(u8, lhs, ':') ?? lhs.len)]);
    if (!isAllPlainIdent(fname)) return null;

    let rhs = trimBoth(rest[eq_pos + 1 ..]);
    let is_async = false;
    if (std.mem.startsWith(u8, rhs, "async ")) { is_async = true; rhs = trimBoth(rhs[6..]); }

    let generics = OwnedBytes.init(alloc);
    let after_gen = rhs;
    if (rhs.len > 0 && rhs[0] == '<') {
        const gt_opt = findMatchingDelim(rhs, 0, '<', '>');
        if (gt_opt == null) return null;
        const g = simplifyTsGenerics(alloc, rhs[0 .. gt_opt.? + 1])?;
        generics.appendSlice(g.asSlice())?;
        after_gen = trimBoth(rhs[gt_opt.? + 1 ..]);
    }
    if (after_gen.len == 0 || after_gen[0] != '(') return null;
    const rp_opt = findMatchingDelim(after_gen, 0, '(', ')');
    if (rp_opt == null) return null;
    const rp = rp_opt.?;
    const params_raw = after_gen[1..rp];
    const after_params = trimBoth(after_gen[rp + 1 ..]);

    // Find top-level `=>`
    let arrow_pos: usize? = null;
    let dp: i32 = 0;
    let da: i32 = 0;
    let db: i32 = 0;
    let dbr: i32 = 0;
    let idx: usize = 0;
    while (idx + 1 < after_params.len) : (idx += 1) {
        const c = after_params[idx];
        if (c == '(') dp += 1;
        else if (c == ')' && dp > 0) dp -= 1;
        else if (c == '<') da += 1;
        else if (c == '>' && !(idx > 0 && after_params[idx - 1] == '=') && da > 0) da -= 1;
        else if (c == '[') db += 1;
        else if (c == ']' && db > 0) db -= 1;
        else if (c == '{') dbr += 1;
        else if (c == '}' && dbr > 0) dbr -= 1;
        else if (c == '=' && after_params[idx + 1] == '>' && dp == 0 && da == 0 && db == 0 && dbr == 0) {
            arrow_pos = idx;
            break;
        }
    }
    if (arrow_pos == null) return null;
    const ap = arrow_pos.?;
    const before_arr = trimBoth(after_params[0..ap]);
    let ret_str = OwnedBytes.init(alloc);
    if (before_arr.len > 0 && before_arr[0] == ':') {
        const r = formatReturnType(alloc, trimBoth(before_arr[1..]), true, todo_count)?;
        ret_str.appendSlice(r.asSlice())?;
    }
    const body = trimBoth(after_params[ap + 2 ..]);
    const pr = convertTsParams(alloc, params_raw, false, todo_count)?;
    const pjoined = pr.params.join(alloc, ", ")?;
    const pub_kw: []const u8 = if (is_pub) "pub " else "";
    const async_kw: []const u8 = if (is_async) "async " else "";

    if (body.len > 0 && body[0] == '{') {
        const conv_body = convertTsExpr(alloc, body, todo_count)?;
        let out = OwnedBytes.init(alloc);
        out.appendFmt("{s}{s}{s}fn {s}{s}({s}){s} {s}", .{
            indent, pub_kw, async_kw, fname, generics.asSlice(), pjoined.asSlice(), ret_str.asSlice(), conv_body.asSlice(),
        })?;
        return out;
    }
    if (body.len > 0) {
        const conv_expr = convertTsExpr(alloc, trimEndChar(body, ';'), todo_count)?;
        let out = OwnedBytes.init(alloc);
        out.appendFmt("{s}{s}{s}fn {s}{s}({s}){s} {{ return {s}; }}", .{
            indent, pub_kw, async_kw, fname, generics.asSlice(), pjoined.asSlice(), ret_str.asSlice(), conv_expr.asSlice(),
        })?;
        return out;
    }
    return null;
}

/// Convert a class constructor, method, getter, or setter.
pub fn tryConvertClassMember(
    alloc: std.mem.Allocator,
    trimmed: []const u8,
    indent: []const u8,
    class_name: []const u8,
    mutates_self: bool,
    todo_count: *usize,
): RaiiColError!(ClassMemberResult?) {
    let rest = trimmed;
    let is_static = false;
    let is_async = false;
    let is_pub = true;

    while (true) {
        if (std.mem.startsWith(u8, rest, "public ")) { is_pub = true; rest = trimBoth(rest[7..]); }
        else if (std.mem.startsWith(u8, rest, "private ")) { is_pub = false; rest = trimBoth(rest[8..]); }
        else if (std.mem.startsWith(u8, rest, "protected ")) { is_pub = false; rest = trimBoth(rest[10..]); }
        else if (std.mem.startsWith(u8, rest, "static ")) { is_static = true; rest = trimBoth(rest[7..]); }
        else if (std.mem.startsWith(u8, rest, "async ")) { is_async = true; rest = trimBoth(rest[6..]); }
        else if (std.mem.startsWith(u8, rest, "override ")) rest = trimBoth(rest[9..]);
        else if (std.mem.startsWith(u8, rest, "abstract ")) rest = trimBoth(rest[9..]);
        else if (std.mem.startsWith(u8, rest, "readonly ")) rest = trimBoth(rest[9..]);
        else break;
    }

    // 1. `constructor(args) {`
    if (std.mem.startsWith(u8, rest, "constructor")) {
        const after_ctor = trimBoth(rest[11..]);
        if (after_ctor.len > 0 && after_ctor[0] == '(') {
            if (rparen := findMatchingDelim(after_ctor, 0, '(', ')')) {
                const params_raw = after_ctor[1..rparen];
                const tail = trimBoth(after_ctor[rparen + 1 ..]);
                if (std.mem.eql(u8, tail, ";")) {
                    let line = OwnedBytes.init(alloc);
                    line.appendFmt("{s}// [ts-overload] constructor({s});", .{ indent, params_raw })?;
                    return ClassMemberResult{
                        line: line,
                        ctor_field_names: TsStrList.init(alloc),
                        ctor_field_types: TsStrList.init(alloc),
                    };
                }
                let pr = convertTsParams(alloc, params_raw, true, todo_count)?;
                const pjoined = pr.params.join(alloc, ", ")?;
                let cnames = TsStrList.init(alloc);
                let ctypes = TsStrList.init(alloc);
                let fi: usize = 0;
                while (fi < pr.ctor_field_names.count()) : (fi += 1) {
                    cnames.push(pr.ctor_field_names.get(fi))?;
                    ctypes.push(pr.ctor_field_types.get(fi))?;
                }

                if (tail.len >= 2 && tail[0] == '{' && tail[tail.len - 1] == '}') {
                    const inner = trimBoth(tail[1 .. tail.len - 1]);
                    let line = OwnedBytes.init(alloc);
                    if (inner.len == 0 && cnames.isEmpty()) {
                        line.appendFmt("{s}pub static fn init({s}): {s} {{ return {s}{{}}; }}", .{ indent, pjoined.asSlice(), class_name, class_name })?;
                    } else {
                        line.appendFmt("{s}pub static fn init({s}): {s} {{ let self_val: {s} = {s}{{}};", .{ indent, pjoined.asSlice(), class_name, class_name, class_name })?;
                        let k: usize = 0;
                        while (k < cnames.count()) : (k += 1) {
                            line.appendFmt(" self_val.{s} = {s};", .{ cnames.get(k), cnames.get(k) })?;
                        }
                        if (inner.len > 0) {
                            const conv_inner = convertTsExpr(alloc, inner, todo_count)?;
                            const norm_inner = replaceOutsideStrings(alloc, conv_inner.asSlice(), "_.", "self_val.")?;
                            const ni = trimBoth(norm_inner.asSlice());
                            if (ni.len > 0) {
                                const semi: []const u8 = if (ni[ni.len - 1] != ';' && ni[ni.len - 1] != '}') ";" else "";
                                line.appendFmt(" {s}{s}", .{ ni, semi })?;
                            }
                        }
                        line.appendSlice(" return self_val; }")?;
                    }
                    return ClassMemberResult{ line: line, ctor_field_names: cnames, ctor_field_types: ctypes };
                }

                const tail_conv = if (tail.len == 0) OwnedBytes.fromSlice(alloc, "{")? else convertTsExpr(alloc, tail, todo_count)?;
                let line = OwnedBytes.init(alloc);
                line.appendFmt("{s}pub static fn init({s}): {s} {s}\n{s}    let self_val: {s} = {s}{{}};", .{
                    indent, pjoined.asSlice(), class_name, tail_conv.asSlice(), indent, class_name, class_name,
                })?;
                let k: usize = 0;
                while (k < cnames.count()) : (k += 1) {
                    line.appendFmt("\n{s}    self_val.{s} = {s};", .{ indent, cnames.get(k), cnames.get(k) })?;
                }
                return ClassMemberResult{ line: line, ctor_field_names: cnames, ctor_field_types: ctypes };
            }
        }
    }

    // 2. Getter / Setter
    let acc_pfx: []const u8 = "";
    if (std.mem.startsWith(u8, rest, "get ") && std.mem.indexOfScalar(u8, rest, '(') != null) {
        acc_pfx = "get_";
        rest = trimBoth(rest[4..]);
    } else if (std.mem.startsWith(u8, rest, "set ") && std.mem.indexOfScalar(u8, rest, '(') != null) {
        acc_pfx = "set_";
        rest = trimBoth(rest[4..]);
    }

    // 3. Regular method
    let priv_pfx: []const u8 = "";
    let ident_rest = rest;
    if (rest.len > 0 && rest[0] == '#') {
        priv_pfx = "_priv_";
        ident_rest = rest[1..];
    }
    let name_end: usize = 0;
    while (name_end < ident_rest.len && isPlainIdentByte(ident_rest[name_end])) : (name_end += 1) {}
    if (name_end == 0) return null;
    const mname = ident_rest[0..name_end];
    const skip_kws: [9][]const u8 = .{ "if", "for", "while", "switch", "catch", "return", "const", "let", "var" };
    let ki: usize = 0;
    while (ki < skip_kws.len) : (ki += 1) {
        if (std.mem.eql(u8, mname, skip_kws[ki])) return null;
    }

    const after_name = trimBoth(ident_rest[name_end..]);
    let generics = OwnedBytes.init(alloc);
    let after_gen = after_name;
    if (after_name.len > 0 && after_name[0] == '<') {
        const gt_opt = findMatchingDelim(after_name, 0, '<', '>');
        if (gt_opt == null) return null;
        const g = simplifyTsGenerics(alloc, after_name[0 .. gt_opt.? + 1])?;
        generics.appendSlice(g.asSlice())?;
        after_gen = trimBoth(after_name[gt_opt.? + 1 ..]);
    }
    if (after_gen.len == 0 || after_gen[0] != '(') return null;
    const rp_opt = findMatchingDelim(after_gen, 0, '(', ')');
    if (rp_opt == null) return null;
    const rp = rp_opt.?;
    const after_params = trimBoth(after_gen[rp + 1 ..]);
    const lb_opt = std.mem.indexOfScalar(u8, after_params, '{');
    if (lb_opt == null) return null;
    const lbrace = lb_opt.?;

    const before_b = trimBoth(after_params[0..lbrace]);
    let ret_str = OwnedBytes.init(alloc);
    if (before_b.len > 0 && before_b[0] == ':') {
        const r = formatReturnType(alloc, trimBoth(before_b[1..]), true, todo_count)?;
        ret_str.appendSlice(r.asSlice())?;
    }
    const pr = convertTsParams(alloc, after_gen[1..rp], false, todo_count)?;
    let all_params = TsStrList.init(alloc);
    if (!is_static && (mutates_self || std.mem.eql(u8, acc_pfx, "set_"))) {
        all_params.push("*_")?;
    }
    let pi: usize = 0;
    while (pi < pr.params.count()) : (pi += 1) {
        all_params.push(pr.params.get(pi))?;
    }
    const pjoined = all_params.join(alloc, ", ")?;
    const conv_tail = convertTsExpr(alloc, after_params[lbrace..], todo_count)?;

    const pub_kw: []const u8 = if (is_pub && priv_pfx.len == 0) "pub " else "";
    const static_kw: []const u8 = if (is_static) "static " else "";
    const async_kw: []const u8 = if (is_async) "async " else "";

    let line = OwnedBytes.init(alloc);
    line.appendFmt("{s}{s}{s}{s}fn {s}{s}{s}{s}({s}){s} {s}", .{
        indent, pub_kw, static_kw, async_kw, acc_pfx, priv_pfx, mname, generics.asSlice(), pjoined.asSlice(), ret_str.asSlice(), conv_tail.asSlice(),
    })?;
    return ClassMemberResult{
        line: line,
        ctor_field_names: TsStrList.init(alloc),
        ctor_field_types: TsStrList.init(alloc),
    };
}

/// Convert a single interface or class field line.
pub fn convertFieldLine(
    alloc: std.mem.Allocator,
    trimmed: []const u8,
    indent: []const u8,
    is_struct: bool,
    todo_count: *usize,
): RaiiColError!(OwnedBytes?) {
    let rest = trimBoth(trimEndChar(trimEndChar(trimBoth(trimmed), ';'), ','));
    let is_pub = is_struct;
    while (true) {
        if (std.mem.startsWith(u8, rest, "public ")) { is_pub = true; rest = trimBoth(rest[7..]); }
        else if (std.mem.startsWith(u8, rest, "private ")) { is_pub = false; rest = trimBoth(rest[8..]); }
        else if (std.mem.startsWith(u8, rest, "protected ")) { is_pub = false; rest = trimBoth(rest[10..]); }
        else if (std.mem.startsWith(u8, rest, "readonly ")) rest = trimBoth(rest[9..]);
        else if (std.mem.startsWith(u8, rest, "override ")) rest = trimBoth(rest[9..]);
        else if (std.mem.startsWith(u8, rest, "declare ")) rest = trimBoth(rest[8..]);
        else break;
    }
    if (rest.len == 0) return null;

    if (rest[0] == '[') {
        todo_count.* += 1;
        let out = OwnedBytes.init(alloc);
        out.appendFmt("{s}// TODO(cap-migrate): index signature `{s}` -> use Map<K, V>", .{ indent, trimmed })?;
        return out;
    }
    if (std.mem.indexOfScalar(u8, rest, '(') != null && std.mem.indexOfScalar(u8, rest, '=') == null) {
        const bp = trimBoth(rest[0 .. std.mem.indexOfScalar(u8, rest, '(').?]);
        if (std.mem.indexOfScalar(u8, bp, ':') == null) {
            todo_count.* += 1;
            let out = OwnedBytes.init(alloc);
            out.appendFmt("{s}// TODO(cap-migrate): interface method `{s}` -> move to trait/impl", .{ indent, trimmed })?;
            return out;
        }
    }

    let decl_part = rest;
    let has_init = false;
    let init_val: []const u8 = "";
    if (!is_struct) {
        if (eq_pos := findTopLevelAssignEq(rest)) {
            decl_part = trimBoth(rest[0..eq_pos]);
            has_init = true;
            init_val = trimBoth(rest[eq_pos + 1 ..]);
        }
    }

    let raw_name = decl_part;
    let has_ty = false;
    let raw_ty: []const u8 = "";
    if (colon := std.mem.indexOfScalar(u8, decl_part, ':')) {
        raw_name = trimBoth(decl_part[0..colon]);
        has_ty = true;
        raw_ty = trimBoth(decl_part[colon + 1 ..]);
    }

    const is_optional = raw_name.len > 0 && raw_name[raw_name.len - 1] == '?';
    let fname_raw = trimBoth(trimEndChar(trimEndChar(raw_name, '?'), '!'));
    if (fname_raw.len >= 2 && ((fname_raw[0] == '"' && fname_raw[fname_raw.len - 1] == '"') || (fname_raw[0] == '\'' && fname_raw[fname_raw.len - 1] == '\''))) {
        fname_raw = trimBoth(fname_raw[1 .. fname_raw.len - 1]);
    }
    let fname = OwnedBytes.init(alloc);
    if (fname_raw.len > 0 && fname_raw[0] == '#') {
        is_pub = false;
        fname.appendFmt("_priv_{s}", .{fname_raw[1..]})?;
    } else {
        fname.appendSlice(fname_raw)?;
    }
    if (!isAllPlainIdent(fname.asSlice())) return null;

    let cp_ty = OwnedBytes.init(alloc);
    if (has_ty) {
        const mapped = mapTsType(alloc, raw_ty, todo_count)?;
        cp_ty.appendSlice(cleanMappedType(mapped.asSlice()))?;
    } else {
        cp_ty.appendSlice("string")?;
    }
    if (is_optional && (cp_ty.length() == 0 || cp_ty.asSlice()[cp_ty.length() - 1] != '?')) {
        cp_ty.appendByte('?')?;
    }

    const pub_kw: []const u8 = if (!is_struct && is_pub) "pub " else "";
    let out = OwnedBytes.init(alloc);
    if (has_init) {
        const conv_val = convertTsExpr(alloc, init_val, todo_count)?;
        out.appendFmt("{s}{s}{s}: {s} = {s};", .{ indent, pub_kw, fname.asSlice(), cp_ty.asSlice(), conv_val.asSlice() })?;
    } else {
        const def = defaultValueForCpType(cp_ty.asSlice());
        if (def.len > 0) out.appendFmt("{s}{s}{s}: {s} = {s};", .{ indent, pub_kw, fname.asSlice(), cp_ty.asSlice(), def })?;
        else out.appendFmt("{s}{s}{s}: {s};", .{ indent, pub_kw, fname.asSlice(), cp_ty.asSlice() })?;
    }
    return out;
}

/// Promote `const x = ...` to `let x = ...` when `x[...]=` or `x.prop =` mutation exists in file.
pub fn promoteMutatedConsts(alloc: std.mem.Allocator, code: []const u8): RaiiColError!OwnedBytes {
    const lines = splitLines(alloc, code)?;
    let mutated = ManagedStringMap<bool>.init(alloc);
    let li: usize = 0;
    while (li < lines.length()) : (li += 1) {
        const t = trimBoth(lines.items[li]);
        if (std.mem.startsWith(u8, t, "//")) continue;
        const c = splitInlineComment(t).code;
        let k: usize = 0;
        while (k < c.len) : (k += 1) {
            if (c[k] == '='
                && !(k + 1 < c.len && (c[k + 1] == '=' || c[k + 1] == '>'))
                && (k == 0 || (c[k - 1] != '=' && c[k - 1] != '!' && c[k - 1] != '<' && c[k - 1] != '>')))
            {
                const lhs = trimEnd(c[0..k]);
                let start: usize = 0;
                let s: usize = 0;
                while (s < lhs.len) : (s += 1) {
                    if (lhs[s] == ';' || lhs[s] == '{') start = s + 1;
                }
                const stmt_lhs = trimBoth(lhs[start..]);
                let re: usize = 0;
                while (re < stmt_lhs.len && isPlainIdentByte(stmt_lhs[re])) : (re += 1) {}
                const root = stmt_lhs[0..re];
                const after_root = stmt_lhs[re..];
                if (root.len > 0 && after_root.len > 0 && (after_root[0] == '[' || after_root[0] == '.')) {
                    mutated.put(root, true)?;
                }
            }
        }
    }
    if (mutated.isEmpty()) return OwnedBytes.fromSlice(alloc, code);
    let out = OwnedBytes.init(alloc);
    out.reserve(code.len)?;
    let i: usize = 0;
    while (i < lines.length()) : (i += 1) {
        const l = lines.items[i];
        const t = trimStart(l);
        if (std.mem.startsWith(u8, t, "const ")) {
            const rest = t[6..];
            let ve: usize = 0;
            while (ve < rest.len && isPlainIdentByte(rest[ve])) : (ve += 1) {}
            if (mutated.contains(rest[0..ve])) {
                const lead = l[0 .. l.len - t.len];
                out.appendFmt("{s}let {s}\n", .{ lead, rest })?;
                continue;
            }
        }
        out.appendFmt("{s}\n", .{l})?;
    }
    return out;
}

pub fn insertAfterBanner(alloc: std.mem.Allocator, src: []const u8, snippet: []const u8): RaiiColError!OwnedBytes {
    let out = OwnedBytes.init(alloc);
    if (pos := std.mem.indexOf(u8, src, "\n\n")) {
        out.appendSlice(src[0 .. pos + 2])?;
        out.appendSlice(snippet)?;
        out.appendByte('\n')?;
        out.appendSlice(src[pos + 2 ..])?;
    } else {
        out.appendSlice(snippet)?;
        out.appendByte('\n')?;
        out.appendSlice(src)?;
    }
    return out;
}
