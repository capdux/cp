// cpc_cp/src/migrate/js_infer.cp
// 1:1 lossless port of cpc/src/migrate/js_infer.rs (Part 2: Five-Tier JS/MJS/CJS
// Type Recovery & Normalization Preprocessor Pipeline):
//   Stage A: CommonJS (`require`, `module.exports`, `exports.*`) -> ESM normalization
//   Stage B: Prototype constructor + `Foo.prototype.m = function(...)` -> ES6 `class Foo`
//   Stage C: Five-Tier Type Recovery Funnel (L0 `.d.ts` -> L1 JSDoc -> L2 Static/Call-Site
//            Inference -> L3 Pure Generic Promotion -> L4 `JsVal` Fallback) across
//            functions, anonymous `export default function`, arrow functions, class methods,
//            and JSDoc `@type` variable bindings.
// 100% Safe CP + Strict-RAII (0 manual allocators, 0 `std.fs.cwd()`).

import std from "std";
import { OwnedBytes, ManagedVec, ManagedStringMap, RaiiColError } from "cap:col";
import { StrSlice } from "../diagnostic.cp";
import { StringList } from "../resolver.cp";
import { internDeps, trimAscii } from "./deps.cp";
import {
    StrTypeEnv, FnSigRecord, FnSigMap, JsDocInfo,
    isAsciiSpace, trimStart, trimEnd, stripPrefix, stripSuffix,
    isIdent, isJsKeyword, findMatchingParen, splitTopLevel, findBlockEnd,
    braceDelta, findFunctionKeyword, loadSidecarDtsSigs, parseJsdocBlockInto,
    inferExprType, inferParamFromBody, isPurePassthroughBody, inferReturnTypeFromBody
} from "./js_infer_expr.cp";

export {
    JsInferStats, JsPreprocessResult, ProjectCallSiteIndex,
    isJsFilePath, normalizeJsdocType
} from "./js_infer_expr.cp";

// ============================================================================
// Stage A: CommonJS -> ESM Normalization
// ============================================================================

fn normalizeCommonjsLine(alloc: std.mem.Allocator, line: []const u8, stats: *JsInferStats): RaiiColError!OwnedBytes {
    const trimmed_start = trimStart(line);
    const indent = line[0 .. line.len - trimmed_start.len];
    const t = trimAscii(line);

    // 1. `const x = require("pkg");` / `const { a, b } = require("./mod");`
    const decl_rest = stripPrefix(t, "const ") ?? (stripPrefix(t, "let ") ?? stripPrefix(t, "var "));
    if (rest := decl_rest) {
        if (eq := std.mem.indexOfScalar(u8, rest, '=')) {
            const lhs_t = trimAscii(rest[0..eq]);
            let rhs_t = trimAscii(rest[eq + 1 ..]);
            while (std.mem.endsWith(u8, rhs_t, ";")) rhs_t = trimAscii(rhs_t[0 .. rhs_t.len - 1]);
            if (req_a := stripPrefix(rhs_t, "require(")) {
                if (req_inner := stripSuffix(req_a, ")")) {
                    stats.cjs_rewrites += 1;
                    let out = OwnedBytes.init(alloc);
                    out.appendFmt("{s}import {s} from {s};", .{ indent, lhs_t, trimAscii(req_inner) })?;
                    return out;
                }
            }
        }
    }

    // 2. `module.exports = ...`
    if (rhs_raw := stripPrefix(t, "module.exports")) {
        const rhs = trimStart(rhs_raw);
        if (after_eq := stripPrefix(rhs, "=")) {
            let val = trimAscii(after_eq);
            while (std.mem.endsWith(u8, val, ";")) val = trimAscii(val[0 .. val.len - 1]);
            stats.cjs_rewrites += 1;
            let out = OwnedBytes.init(alloc);

            if (std.mem.startsWith(u8, val, "require(")) {
                let qpos: usize? = null;
                let k: usize = 0;
                while (k < val.len) : (k += 1) {
                    if (val[k] == '"' || val[k] == '\'') { qpos = k; break; }
                }
                if (sq := qpos) {
                    const qch = val[sq];
                    if (erel := std.mem.indexOfScalar(u8, val[sq + 1 ..], qch)) {
                        out.appendFmt("{s}// [cap-migrate] re-export from \"{s}\"", .{ indent, val[sq + 1 .. sq + 1 + erel] })?;
                        return out;
                    }
                }
                out.appendFmt("{s}// [cap-migrate] {s}", .{ indent, t })?;
                return out;
            }

            if (val.len >= 2 && val[0] == '{' && val[val.len - 1] == '}') {
                const inner = val[1 .. val.len - 1];
                let all_simple = true;
                let ps: usize = 0;
                let k: usize = 0;
                while (k <= inner.len) : (k += 1) {
                    if (k == inner.len || inner[k] == ',') {
                        const part = trimAscii(inner[ps..k]);
                        ps = k + 1;
                        if (part.len > 0 && !isIdent(part)) { all_simple = false; break; }
                    }
                }
                if (all_simple) {
                    out.appendFmt("{s}export {s};", .{ indent, val })?;
                } else {
                    out.appendFmt("{s}export default {s};", .{ indent, val })?;
                }
                return out;
            }

            if (std.mem.startsWith(u8, val, "function") || std.mem.startsWith(u8, val, "async function")) {
                out.appendFmt("{s}export default {s}", .{ indent, val })?;
                return out;
            }
            out.appendFmt("{s}export default {s};", .{ indent, val })?;
            return out;
        }
    }

    // 3. `exports.foo = ...` / `module.exports.foo = ...`
    if (rest := stripPrefix(t, "exports.") ?? stripPrefix(t, "module.exports.")) {
        if (eq := std.mem.indexOfScalar(u8, rest, '=')) {
            const name = trimAscii(rest[0..eq]);
            const rhs_t = trimAscii(rest[eq + 1 ..]);
            if (isIdent(name)) {
                stats.cjs_rewrites += 1;
                let out = OwnedBytes.init(alloc);
                if (fn_raw := stripPrefix(rhs_t, "function")) {
                    const fn_rest = trimStart(fn_raw);
                    if (fn_rest.len > 0 && fn_rest[0] == '(') {
                        out.appendFmt("{s}export function {s}{s}", .{ indent, name, fn_rest })?;
                        return out;
                    }
                } else if (fn_raw := stripPrefix(rhs_t, "async function")) {
                    const fn_rest = trimStart(fn_raw);
                    if (fn_rest.len > 0 && fn_rest[0] == '(') {
                        out.appendFmt("{s}export async function {s}{s}", .{ indent, name, fn_rest })?;
                        return out;
                    }
                }
                out.appendFmt("{s}export const {s} = {s}", .{ indent, name, rhs_t })?;
                return out;
            }
        }
    }

    return OwnedBytes.fromSlice(alloc, line);
}

// ============================================================================
// Stage B: Prototype Constructor + `.prototype.` -> ES6 `class`
// ============================================================================

struct LineSpan {
    start: usize = 0,
    end: usize = 0,
}

struct ProtoMethodChunk {
    cls_name: StrSlice = StrSlice{},
    line_start: u32 = 0,
    line_len: u32 = 0,
}

fn rewritePrototypeClasses(alloc: std.mem.Allocator, lines: &StringList, stats: *JsInferStats): RaiiColError!StringList {
    let chunks = ManagedVec<ProtoMethodChunk>.init(alloc);
    let chunk_lines = StringList.init(alloc);
    let chunk_pool = OwnedBytes.init(alloc);
    let skip_ranges = ManagedVec<LineSpan>.init(alloc);
    let consumed_classes = ManagedStringMap<bool>.init(alloc);

    let i: usize = 0;
    while (i < lines.count()) {
        const t = trimAscii(lines.get(i));
        if (proto_pos := std.mem.indexOf(u8, t, ".prototype.")) {
            const cls_name = trimAscii(t[0..proto_pos]);
            const after_proto = t[proto_pos + 11 ..];
            if (isIdent(cls_name)) {
                if (eq := std.mem.indexOfScalar(u8, after_proto, '=')) {
                    const mname = trimAscii(after_proto[0..eq]);
                    const rhs_t = trimAscii(after_proto[eq + 1 ..]);
                    if (isIdent(mname) && (std.mem.startsWith(u8, rhs_t, "function") || std.mem.startsWith(u8, rhs_t, "async function"))) {
                        const end_i = findBlockEnd(lines, i);
                        const is_async = std.mem.startsWith(u8, rhs_t, "async ");
                        const paren_pos = std.mem.indexOfScalar(u8, rhs_t, '(') ?? rhs_t.len;
                        const header_tail = rhs_t[paren_pos..];

                        const lstart = chunk_lines.count() as u32;
                        let hdr = OwnedBytes.init(alloc);
                        hdr.appendFmt("    {s}{s}{s}", .{ if (is_async) "async " else "", mname, header_tail })?;
                        chunk_lines.push(hdr.asSlice())?;

                        let k = i + 1;
                        while (k <= end_i && k < lines.count()) : (k += 1) {
                            const l = lines.get(k);
                            if (k == end_i && std.mem.eql(u8, trimAscii(l), "};")) {
                                chunk_lines.push("    }")?;
                            } else {
                                hdr.clear();
                                hdr.appendSlice("    ")?;
                                hdr.appendSlice(l)?;
                                chunk_lines.push(hdr.asSlice())?;
                            }
                        }

                        chunks.push(ProtoMethodChunk{
                            cls_name: internDeps(&chunk_pool, cls_name)?,
                            line_start: lstart,
                            line_len: (chunk_lines.count() as u32) - lstart,
                        })?;
                        skip_ranges.push(LineSpan{ start: i, end: end_i })?;
                        i = end_i + 1;
                        continue;
                    }
                }
            }
        }
        i += 1;
    }

    if (chunks.len == 0) {
        let copy = StringList.init(alloc);
        let k: usize = 0;
        while (k < lines.count()) : (k += 1) copy.push(lines.get(k))?;
        return copy;
    }

    let out = StringList.init(alloc);
    let buf = OwnedBytes.init(alloc);
    const cp = chunk_pool.asSlice();
    let idx: usize = 0;
    while (idx < lines.count()) {
        let skipped = false;
        let si: usize = 0;
        while (si < skip_ranges.len) : (si += 1) {
            if (idx >= skip_ranges.items[si].start && idx <= skip_ranges.items[si].end) {
                skipped = true;
                break;
            }
        }
        if (skipped) { idx += 1; continue; }

        const t = trimAscii(lines.get(idx));
        const exported = std.mem.startsWith(u8, t, "export ");
        let body_t = t;
        if (r := stripPrefix(body_t, "export ")) body_t = r;
        if (r := stripPrefix(body_t, "default ")) body_t = r;

        if (after_fn := stripPrefix(body_t, "function ")) {
            if (paren := std.mem.indexOfScalar(u8, after_fn, '(')) {
                const cname = trimAscii(after_fn[0..paren]);
                let has_methods = false;
                if (!consumed_classes.contains(cname)) {
                    let ci: usize = 0;
                    while (ci < chunks.len) : (ci += 1) {
                        if (std.mem.eql(u8, chunks.items[ci].cls_name.slice(cp), cname)) {
                            has_methods = true;
                            break;
                        }
                    }
                }
                if (has_methods) {
                    consumed_classes.put(cname, true)?;
                    const end_idx = findBlockEnd(lines, idx);
                    stats.proto_classes += 1;

                    buf.clear();
                    buf.appendFmt("{s}class {s} {{", .{ if (exported) "export " else "", cname })?;
                    out.push(buf.asSlice())?;

                    buf.clear();
                    buf.appendFmt("    constructor{s}", .{after_fn[paren..]})?;
                    out.push(buf.asSlice())?;

                    let k = idx + 1;
                    while (k <= end_idx && k < lines.count()) : (k += 1) {
                        buf.clear();
                        buf.appendSlice("    ")?;
                        buf.appendSlice(lines.get(k))?;
                        out.push(buf.asSlice())?;
                    }

                    let ci: usize = 0;
                    while (ci < chunks.len) : (ci += 1) {
                        const ch = chunks.items[ci];
                        if (std.mem.eql(u8, ch.cls_name.slice(cp), cname)) {
                            let ml: usize = 0;
                            while (ml < (ch.line_len as usize)) : (ml += 1) {
                                out.push(chunk_lines.get((ch.line_start as usize) + ml))?;
                            }
                        }
                    }

                    out.push("}")?;
                    idx = end_idx + 1;
                    continue;
                }
            }
        }
        out.push(lines.get(idx))?;
        idx += 1;
    }
    return out;
}

// ============================================================================
// Stage C: Five-Tier Signature Resolution & Header Rewriters
// ============================================================================

struct ResolvedFnSig {
    generic_params: StringList,
    new_params: StringList,
    ret_annot: OwnedBytes,

    static fn init(alloc: std.mem.Allocator): ResolvedFnSig {
        return ResolvedFnSig{
            generic_params: StringList.init(alloc),
            new_params: StringList.init(alloc),
            ret_annot: OwnedBytes.init(alloc),
        };
    }

    ~init() {
        _.generic_params.~init();
        _.new_params.~init();
        _.ret_annot.~init();
    }

    fn appendGenerics(out: *OwnedBytes): RaiiColError!void {
        if (_.generic_params.isEmpty()) return;
        out.appendByte('<')?;
        let i: usize = 0;
        while (i < _.generic_params.count()) : (i += 1) {
            if (i > 0) out.appendSlice(", ")?;
            out.appendSlice(_.generic_params.get(i))?;
        }
        out.appendByte('>')?;
    }

    fn appendParams(out: *OwnedBytes): RaiiColError!void {
        let i: usize = 0;
        while (i < _.new_params.count()) : (i += 1) {
            if (i > 0) out.appendSlice(", ")?;
            out.appendSlice(_.new_params.get(i))?;
        }
    }
}

fn hasExplicitParamType(p: []const u8): bool {
    const before_eq = if (eq := std.mem.indexOfScalar(u8, p, '=')) p[0..eq] else p;
    return std.mem.indexOfScalar(u8, before_eq, ':') != null;
}

fn joinLineRange(alloc: std.mem.Allocator, lines: &StringList, start_idx: usize, end_idx: usize): RaiiColError!OwnedBytes {
    let out = OwnedBytes.init(alloc);
    let idx = start_idx;
    while (idx <= end_idx && idx < lines.count()) : (idx += 1) {
        if (idx > start_idx) out.appendByte('\n')?;
        out.appendSlice(lines.get(idx))?;
    }
    return out;
}

fn resolveFnSignature(
    alloc: std.mem.Allocator,
    fn_name: ([]const u8)?,
    params_raw: []const u8,
    lines: &StringList,
    body_start: usize,
    body_end: usize,
    arrow_expr: ([]const u8)?,
    has_explicit_ret: bool,
    allow_return_annot: bool,
    allow_l3_generic: bool,
    dts_sigs: &FnSigMap,
    jsdoc: (&JsDocInfo)?,
    call_sites: &ProjectCallSiteIndex,
    stats: *JsInferStats,
    used_jsval: *bool,
): RaiiColError!ResolvedFnSig {
    let out = ResolvedFnSig.init(alloc);
    const body_buf = if (expr := arrow_expr) OwnedBytes.fromSlice(alloc, expr)? else joinLineRange(alloc, lines, body_start, body_end)?;
    const body_text = body_buf.asSlice();

    const dts_rec: FnSigRecord? = if (nm := fn_name) dts_sigs.get(nm) else null;
    const raw_params = splitTopLevel(alloc, params_raw, ',')?;

    if (doc := jsdoc) {
        let k: usize = 0;
        while (k < doc.templates.count()) : (k += 1) out.generic_params.push(doc.templates.get(k))?;
    } else if (ds := dts_rec) {
        let k: usize = 0;
        while (k < (ds.tp_len as usize)) : (k += 1) {
            out.generic_params.push(dts_sigs.text(dts_sigs.type_params.items[(ds.tp_start as usize) + k]))?;
        }
    }

    let param_types = StrTypeEnv.init(alloc);
    let l3_generic_ret = false;
    let pbuf = OwnedBytes.init(alloc);

    let idx: usize = 0;
    while (idx < raw_params.count()) : (idx += 1) {
        const p_raw = trimAscii(raw_params.get(idx));
        if (p_raw.len == 0) continue;

        if (hasExplicitParamType(p_raw)) {
            if (col := std.mem.indexOfScalar(u8, p_raw, ':')) {
                let pn = trimAscii(p_raw[0..col]);
                if (std.mem.startsWith(u8, pn, "...")) pn = pn[3..];
                let pt = trimAscii(p_raw[col + 1 ..]);
                if (eq := std.mem.indexOfScalar(u8, pt, '=')) pt = trimAscii(pt[0..eq]);
                param_types.put(pn, pt)?;
            }
            out.new_params.push(p_raw)?;
            continue;
        }

        const is_rest = std.mem.startsWith(u8, p_raw, "...");
        const p_no_rest = if (is_rest) p_raw[3..] else p_raw;
        let pname = trimAscii(p_no_rest);
        let default_val: ([]const u8)? = null;
        if (eq := std.mem.indexOfScalar(u8, p_no_rest, '=')) {
            pname = trimAscii(p_no_rest[0..eq]);
            default_val = trimAscii(p_no_rest[eq + 1 ..]);
        }

        if (!isIdent(pname)) {
            used_jsval.* = true;
            stats.l4_jsval += 1;
            pbuf.clear();
            pbuf.appendFmt("{s}: JsVal", .{p_raw})?;
            out.new_params.push(pbuf.asSlice())?;
            continue;
        }

        let is_passthrough = false;
        if (allow_l3_generic && raw_params.count() == 1) {
            if (expr := arrow_expr) {
                is_passthrough = std.mem.eql(u8, trimAscii(expr), pname);
            } else {
                is_passthrough = isPurePassthroughBody(alloc, pname, lines, body_start, body_end)?;
            }
        }

        let resolved_ty = OwnedBytes.init(alloc);
        let found = false;

        // L0: Sidecar .d.ts
        if (ds := dts_rec) {
            if (ty := dts_sigs.paramTypeAt(ds, idx)) {
                stats.l0_dts += 1;
                resolved_ty.appendSlice(ty)?;
                found = true;
            }
        }
        // L1: JSDoc @param
        if (!found) {
            if (doc := jsdoc) {
                if (ty := doc.params.get(pname)) {
                    stats.l1_jsdoc += 1;
                    resolved_ty.appendSlice(ty)?;
                    found = true;
                }
            }
        }
        // L2a: Default parameter literal
        if (!found) {
            if (dv := default_val) {
                if (inf := inferExprType(alloc, dv, &param_types)?) {
                    stats.l2_inferred += 1;
                    resolved_ty.appendSlice(inf.asSlice())?;
                    found = true;
                }
            }
        }
        // L2b: Cross-file TS -> JS call-site argument propagation
        if (!found) {
            if (nm := fn_name) {
                if (cty := call_sites.getArgType(nm, idx)) {
                    if (!std.mem.eql(u8, cty, "JsVal")) {
                        stats.l2_inferred += 1;
                        resolved_ty.appendSlice(cty)?;
                        found = true;
                    }
                }
            }
        }
        // L2c: Intra-function body usage constraints
        if (!found) {
            if (bty := inferParamFromBody(alloc, pname, body_text)?) {
                stats.l2_inferred += 1;
                resolved_ty.appendSlice(bty)?;
                found = true;
            }
        }
        // L3: Pure polymorphic passthrough
        if (!found && is_passthrough) {
            stats.l3_generic += 1;
            if (out.generic_params.isEmpty()) out.generic_params.push("T")?;
            l3_generic_ret = true;
            resolved_ty.appendSlice("T")?;
            found = true;
        }
        // L4: Explicit JsVal fallback
        if (!found) {
            stats.l4_jsval += 1;
            used_jsval.* = true;
            resolved_ty.appendSlice(if (is_rest) "JsVal[]" else "JsVal")?;
        }

        const rty_s = resolved_ty.asSlice();
        if (std.mem.eql(u8, rty_s, "JsVal") || std.mem.eql(u8, rty_s, "JsVal[]")) {
            used_jsval.* = true;
        }
        param_types.put(pname, rty_s)?;

        const rest_pfx: []const u8 = if (is_rest) "..." else "";
        pbuf.clear();
        if (dv := default_val) {
            pbuf.appendFmt("{s}{s}: {s} = {s}", .{ rest_pfx, pname, rty_s, dv })?;
        } else {
            pbuf.appendFmt("{s}{s}: {s}", .{ rest_pfx, pname, rty_s })?;
        }
        out.new_params.push(pbuf.asSlice())?;
    }

    // Return type inference
    if (allow_return_annot && !has_explicit_ret) {
        let ret_done = false;
        if (ds := dts_rec) {
            if (ds.has_ret) {
                stats.l0_dts += 1;
                out.ret_annot.appendFmt(": {s}", .{dts_sigs.text(ds.ret_ty)})?;
                ret_done = true;
            }
        }
        if (!ret_done) {
            if (doc := jsdoc) {
                if (doc.has_ret_ty) {
                    stats.l1_jsdoc += 1;
                    const rt = doc.ret_ty.asSlice();
                    if (std.mem.eql(u8, rt, "JsVal")) used_jsval.* = true;
                    out.ret_annot.appendFmt(": {s}", .{rt})?;
                    ret_done = true;
                }
            }
        }
        if (!ret_done && l3_generic_ret) {
            out.ret_annot.appendSlice(": T")?;
            ret_done = true;
        }
        if (!ret_done) {
            if (expr := arrow_expr) {
                const et = trimAscii(expr);
                if (et.len > 0) {
                    if (inf := inferExprType(alloc, et, &param_types)?) {
                        stats.l2_inferred += 1;
                        const rt = inf.asSlice();
                        if (std.mem.eql(u8, rt, "JsVal")) used_jsval.* = true;
                        if (!std.mem.eql(u8, rt, "void")) out.ret_annot.appendFmt(": {s}", .{rt})?;
                    } else {
                        stats.l4_jsval += 1;
                        used_jsval.* = true;
                        out.ret_annot.appendSlice(": JsVal")?;
                    }
                }
            } else if (inf := inferReturnTypeFromBody(alloc, lines, body_start, body_end, &param_types)?) {
                stats.l2_inferred += 1;
                const rt = inf.asSlice();
                if (std.mem.eql(u8, rt, "JsVal")) used_jsval.* = true;
                if (!std.mem.eql(u8, rt, "void")) out.ret_annot.appendFmt(": {s}", .{rt})?;
            }
        }
    }

    return out;
}

fn isUntypedJsFunctionHeader(trimmed: []const u8): bool {
    let rest = trimmed;
    if (r := stripPrefix(rest, "export ")) rest = r;
    if (r := stripPrefix(rest, "default ")) rest = r;
    if (r := stripPrefix(rest, "async ")) rest = r;
    if (after_fn := stripPrefix(rest, "function")) {
        if (paren := std.mem.indexOfScalar(u8, after_fn, '(')) {
            const name = trimAscii(after_fn[0..paren]);
            const has_close = std.mem.indexOfScalar(u8, after_fn, ')') != null;
            if (name.len == 0) {
                return std.mem.startsWith(u8, trimmed, "export default ") && has_close;
            }
            return after_fn.len > 0 && isAsciiSpace(after_fn[0]) && isIdent(name) && has_close;
        }
    }
    return false;
}

fn annotateJsFunctionHeader(
    alloc: std.mem.Allocator,
    line: []const u8,
    lines: &StringList,
    start_idx: usize,
    end_idx: usize,
    dts_sigs: &FnSigMap,
    jsdoc: (&JsDocInfo)?,
    call_sites: &ProjectCallSiteIndex,
    stats: *JsInferStats,
    used_jsval: *bool,
): RaiiColError!OwnedBytes {
    const tstart = trimStart(line);
    const indent = line[0 .. line.len - tstart.len];
    const trimmed = trimAscii(line);

    const fn_pos = findFunctionKeyword(trimmed) ?? return OwnedBytes.fromSlice(alloc, line);
    const prefix = trimmed[0 .. fn_pos + 8];
    const after_fn = trimmed[fn_pos + 8 ..];
    const paren = std.mem.indexOfScalar(u8, after_fn, '(') ?? return OwnedBytes.fromSlice(alloc, line);
    const close = findMatchingParen(after_fn, paren) ?? return OwnedBytes.fromSlice(alloc, line);

    const before_paren = after_fn[0..paren];
    const fn_name = trimAscii(before_paren);
    const params_raw = after_fn[paren + 1 .. close];
    const tail = after_fn[close + 1 ..];
    const has_explicit_ret = trimStart(tail).len > 0 && trimStart(tail)[0] == ':';
    const lookup_name: []const u8 = if (fn_name.len == 0) "default" else fn_name;

    const resolved = resolveFnSignature(
        alloc, lookup_name, params_raw, lines, start_idx, end_idx, null,
        has_explicit_ret, true, true, dts_sigs, jsdoc, call_sites, stats, used_jsval,
    )?;

    let out = OwnedBytes.init(alloc);
    out.appendSlice(indent)?;
    out.appendSlice(prefix)?;
    out.appendSlice(before_paren)?;
    resolved.appendGenerics(&out)?;
    out.appendByte('(')?;
    resolved.appendParams(&out)?;
    out.appendByte(')')?;
    out.appendSlice(resolved.ret_annot.asSlice())?;
    out.appendSlice(tail)?;
    return out;
}

struct ArrowFnHeader {
    decl_kw: []const u8 = "",
    fn_name: []const u8 = "",
    is_async: bool = false,
    params_raw: []const u8 = "",
    has_explicit_ret: bool = false,
    after_close: []const u8 = "",
    after_arrow: []const u8 = "",
    single_bare_param: bool = false,
}

fn parseArrowFnHeader(trimmed: []const u8): ArrowFnHeader? {
    const kws: [6]([]const u8) = ["export const ", "export let ", "export var ", "const ", "let ", "var "];
    let decl_kw: []const u8 = "";
    let ki: usize = 0;
    while (ki < kws.len) : (ki += 1) {
        if (std.mem.startsWith(u8, trimmed, kws[ki])) { decl_kw = kws[ki]; break; }
    }
    if (decl_kw.len == 0) return null;

    const rest = trimmed[decl_kw.len..];
    const eq_pos = std.mem.indexOfScalar(u8, rest, '=') ?? return null;
    const rhs_all = rest[eq_pos + 1 ..];
    if (rhs_all.len > 0 && (rhs_all[0] == '=' || rhs_all[0] == '>')) return null;

    const fn_name = trimAscii(rest[0..eq_pos]);
    if (!isIdent(fn_name)) return null;

    const rhs_trim = trimStart(rhs_all);
    let is_async = false;
    let after_async = rhs_trim;
    if (s := stripPrefix(rhs_trim, "async")) {
        if (s.len > 0 && isAsciiSpace(s[0])) {
            is_async = true;
            after_async = trimStart(s);
        }
    }

    if (after_async.len > 0 && after_async[0] == '(') {
        const close = findMatchingParen(after_async, 0) ?? return null;
        const params_raw = after_async[1..close];
        const after_close = after_async[close + 1 ..];
        const arrow_pos = std.mem.indexOf(u8, after_close, "=>") ?? return null;
        const between = trimAscii(after_close[0..arrow_pos]);
        if (between.len > 0 && between[0] != ':') return null;
        if (std.mem.indexOfScalar(u8, between, '{') != null || std.mem.indexOfScalar(u8, between, ';') != null) return null;
        return ArrowFnHeader{
            decl_kw: decl_kw,
            fn_name: fn_name,
            is_async: is_async,
            params_raw: params_raw,
            has_explicit_ret: between.len > 0 && between[0] == ':',
            after_close: after_close,
            after_arrow: after_close[arrow_pos + 2 ..],
            single_bare_param: false,
        };
    }

    const arrow_pos = std.mem.indexOf(u8, after_async, "=>") ?? return null;
    const single_param = trimAscii(after_async[0..arrow_pos]);
    if (!isIdent(single_param) || isJsKeyword(single_param)) return null;
    return ArrowFnHeader{
        decl_kw: decl_kw,
        fn_name: fn_name,
        is_async: is_async,
        params_raw: single_param,
        has_explicit_ret: false,
        after_close: after_async[arrow_pos..],
        after_arrow: after_async[arrow_pos + 2 ..],
        single_bare_param: true,
    };
}

fn annotateArrowFnHeader(
    alloc: std.mem.Allocator,
    line: []const u8,
    info: ArrowFnHeader,
    lines: &StringList,
    line_idx: usize,
    dts_sigs: &FnSigMap,
    jsdoc: (&JsDocInfo)?,
    call_sites: &ProjectCallSiteIndex,
    stats: *JsInferStats,
    used_jsval: *bool,
): RaiiColError!OwnedBytes {
    const tstart = trimStart(line);
    const indent = line[0 .. line.len - tstart.len];
    const after_arrow_trim = trimStart(info.after_arrow);
    const is_block = after_arrow_trim.len > 0 && after_arrow_trim[0] == '{';

    let body_end = line_idx;
    let arrow_expr_opt: ([]const u8)? = null;
    if (is_block) {
        body_end = findBlockEnd(lines, line_idx);
    } else {
        let eraw = after_arrow_trim;
        if (eraw.len == 0 && line_idx + 1 < lines.count()) {
            eraw = trimAscii(lines.get(line_idx + 1));
        }
        while (std.mem.endsWith(u8, eraw, ";")) eraw = trimAscii(eraw[0 .. eraw.len - 1]);
        arrow_expr_opt = eraw;
    }

    const resolved = resolveFnSignature(
        alloc, info.fn_name, info.params_raw, lines, line_idx, body_end, arrow_expr_opt,
        info.has_explicit_ret, true, true, dts_sigs, jsdoc, call_sites, stats, used_jsval,
    )?;

    let out = OwnedBytes.init(alloc);
    out.appendSlice(indent)?;
    out.appendSlice(info.decl_kw)?;
    out.appendSlice(info.fn_name)?;
    out.appendSlice(" = ")?;
    if (info.is_async) out.appendSlice("async ")?;
    resolved.appendGenerics(&out)?;
    out.appendByte('(')?;
    resolved.appendParams(&out)?;
    out.appendByte(')')?;
    out.appendSlice(resolved.ret_annot.asSlice())?;
    if (info.single_bare_param) {
        out.appendSlice(" =>")?;
        out.appendSlice(info.after_arrow)?;
    } else {
        out.appendSlice(info.after_close)?;
    }
    return out;
}

fn isClassDeclHeader(trimmed: []const u8): bool {
    let rest = trimmed;
    if (r := stripPrefix(rest, "export ")) rest = r;
    if (r := stripPrefix(rest, "default ")) rest = r;
    if (r := stripPrefix(rest, "abstract ")) rest = r;
    return std.mem.startsWith(u8, rest, "class ") || std.mem.eql(u8, rest, "class{");
}

struct ClassMethodParts {
    modifier_prefix: []const u8 = "",
    method_name: []const u8 = "",
    params_raw: []const u8 = "",
    tail: []const u8 = "",
    has_get: bool = false,
    has_set: bool = false,
}

fn splitClassMethodHeader(trimmed: []const u8): ClassMethodParts? {
    let rest = trimmed;
    let has_get = false;
    let has_set = false;
    const mods: [7]([]const u8) = ["public ", "private ", "protected ", "static ", "async ", "get ", "set "];

    while (true) {
        const prev_len = rest.len;
        let mi: usize = 0;
        while (mi < mods.len) : (mi += 1) {
            if (after := stripPrefix(rest, mods[mi])) {
                if (std.mem.eql(u8, mods[mi], "get ")) has_get = true;
                if (std.mem.eql(u8, mods[mi], "set ")) has_set = true;
                rest = trimStart(after);
                break;
            }
        }
        if (rest.len == prev_len) break;
    }

    const modifier_prefix = trimmed[0 .. trimmed.len - rest.len];
    const paren = std.mem.indexOfScalar(u8, rest, '(') ?? return null;
    const method_name = trimAscii(rest[0..paren]);
    if (!isIdent(method_name) || isJsKeyword(method_name)) return null;

    const close = findMatchingParen(rest, paren) ?? return null;
    const params_raw = rest[paren + 1 .. close];
    const tail = rest[close + 1 ..];
    const tt = trimStart(tail);
    const valid_tail = (tt.len > 0 && tt[0] == '{')
        || (tt.len > 0 && tt[0] == ':' && std.mem.indexOfScalar(u8, tt, '{') != null);
    if (!valid_tail) return null;

    return ClassMethodParts{
        modifier_prefix: modifier_prefix,
        method_name: method_name,
        params_raw: params_raw,
        tail: tail,
        has_get: has_get,
        has_set: has_set,
    };
}

fn annotateClassMethodHeader(
    alloc: std.mem.Allocator,
    line: []const u8,
    parts: ClassMethodParts,
    lines: &StringList,
    start_idx: usize,
    end_idx: usize,
    dts_sigs: &FnSigMap,
    jsdoc: (&JsDocInfo)?,
    call_sites: &ProjectCallSiteIndex,
    stats: *JsInferStats,
    used_jsval: *bool,
): RaiiColError!OwnedBytes {
    const tstart = trimStart(line);
    const indent = line[0 .. line.len - tstart.len];
    const tt = trimStart(parts.tail);
    const has_explicit_ret = tt.len > 0 && tt[0] == ':';
    const is_ctor_or_set = std.mem.eql(u8, parts.method_name, "constructor") || parts.has_set;
    const allow_ret = !is_ctor_or_set;
    const allow_l3 = !is_ctor_or_set && !parts.has_get;

    const resolved = resolveFnSignature(
        alloc, null, parts.params_raw, lines, start_idx, end_idx, null,
        has_explicit_ret, allow_ret, allow_l3, dts_sigs, jsdoc, call_sites, stats, used_jsval,
    )?;

    let out = OwnedBytes.init(alloc);
    out.appendSlice(indent)?;
    out.appendSlice(parts.modifier_prefix)?;
    out.appendSlice(parts.method_name)?;
    resolved.appendGenerics(&out)?;
    out.appendByte('(')?;
    resolved.appendParams(&out)?;
    out.appendByte(')')?;
    out.appendSlice(resolved.ret_annot.asSlice())?;
    out.appendSlice(parts.tail)?;
    return out;
}

fn injectVarTypeAnnotation(alloc: std.mem.Allocator, line: []const u8, ty: []const u8): RaiiColError!OwnedBytes? {
    const tstart = trimStart(line);
    const indent = line[0 .. line.len - tstart.len];
    const t = trimAscii(line);
    const kws: [5]([]const u8) = ["export const ", "export let ", "const ", "let ", "var "];
    let ki: usize = 0;
    while (ki < kws.len) : (ki += 1) {
        if (rest := stripPrefix(t, kws[ki])) {
            if (eq := std.mem.indexOfScalar(u8, rest, '=')) {
                const lhs_t = trimAscii(rest[0..eq]);
                if (isIdent(lhs_t) && std.mem.indexOfScalar(u8, lhs_t, ':') == null) {
                    let out = OwnedBytes.init(alloc);
                    out.appendFmt("{s}{s}{s}: {s} ={s}", .{ indent, kws[ki], lhs_t, ty, rest[eq + 1 ..] })?;
                    return out;
                }
            }
        }
    }
    return null;
}

// ============================================================================
// Public Entry Point: `preprocessJsToTypedTs`
// ============================================================================

/// Execute the full 3-stage / 5-tier JS -> typed TS recovery pipeline on `source`.
pub fn preprocessJsToTypedTs(
    alloc: std.mem.Allocator,
    source: []const u8,
    abs_js_path: ([]const u8)?,
    call_sites: &ProjectCallSiteIndex,
): RaiiColError!JsPreprocessResult {
    let stats = JsInferStats{};
    const dts_sigs = if (p := abs_js_path) loadSidecarDtsSigs(alloc, p)? else FnSigMap.init(alloc);

    // Stage A: Split lines & CJS -> ESM normalization
    let cjs_lines = StringList.init(alloc);
    let ls: usize = 0;
    let si: usize = 0;
    while (si <= source.len) : (si += 1) {
        if (si == source.len || source[si] == '\n') {
            if (si == source.len && ls == source.len) break;
            let le = si;
            if (le > ls && source[le - 1] == '\r') le -= 1;
            const norm = normalizeCommonjsLine(alloc, source[ls..le], &stats)?;
            cjs_lines.push(norm.asSlice())?;
            ls = si + 1;
        }
    }

    // Stage B: Prototype -> ES6 class
    const lines = rewritePrototypeClasses(alloc, &cjs_lines, &stats)?;

    // Stage C: Walk declarations with JSDoc capture & brace/class scope tracking
    let out_lines = StringList.init(alloc);
    let used_jsval = false;
    let has_pending_jsdoc = false;
    let pending_jsdoc = JsDocInfo.init(alloc);
    let brace_depth: i32 = 0;
    let class_body_depths = ManagedVec<i32>.init(alloc);
    let pending_class_header = false;

    let i: usize = 0;
    while (i < lines.count()) {
        const line = lines.get(i);
        const trimmed = trimAscii(line);

        // Capture `/** ... */` JSDoc block
        if (std.mem.startsWith(u8, trimmed, "/**")) {
            let doc_lines = StringList.init(alloc);
            doc_lines.push(line)?;
            if (!std.mem.endsWith(u8, trimmed, "*/") || std.mem.eql(u8, trimmed, "/**")) {
                while (i + 1 < lines.count()) {
                    i += 1;
                    doc_lines.push(lines.get(i))?;
                    if (std.mem.endsWith(u8, trimAscii(lines.get(i)), "*/")) break;
                }
            }
            parseJsdocBlockInto(alloc, &doc_lines, &pending_jsdoc)?;
            if (pending_jsdoc.has_typedef_iface) {
                out_lines.push(pending_jsdoc.typedef_iface.asSlice())?;
            }
            let dl: usize = 0;
            while (dl < doc_lines.count()) : (dl += 1) out_lines.push(doc_lines.get(dl))?;

            has_pending_jsdoc = true;
            i += 1;
            continue;
        }

        const in_class_scope = class_body_depths.len > 0 && class_body_depths.items[class_body_depths.len - 1] == brace_depth;
        const starts_class = isClassDeclHeader(trimmed);
        const bd = braceDelta(line);
        const doc_ref: (&JsDocInfo)? = if (has_pending_jsdoc) &pending_jsdoc else null;

        let emitted = OwnedBytes.init(alloc);
        if (isUntypedJsFunctionHeader(trimmed)) {
            const block_end = findBlockEnd(&lines, i);
            const rw = annotateJsFunctionHeader(
                alloc, line, &lines, i, block_end, &dts_sigs, doc_ref, call_sites, &stats, &used_jsval,
            )?;
            emitted.appendSlice(rw.asSlice())?;
            has_pending_jsdoc = false;
        } else if (arrow := parseArrowFnHeader(trimmed)) {
            const rw = annotateArrowFnHeader(
                alloc, line, arrow, &lines, i, &dts_sigs, doc_ref, call_sites, &stats, &used_jsval,
            )?;
            emitted.appendSlice(rw.asSlice())?;
            has_pending_jsdoc = false;
        } else if (in_class_scope) {
            if (mparts := splitClassMethodHeader(trimmed)) {
                const block_end = findBlockEnd(&lines, i);
                const rw = annotateClassMethodHeader(
                    alloc, line, mparts, &lines, i, block_end, &dts_sigs, doc_ref, call_sites, &stats, &used_jsval,
                )?;
                emitted.appendSlice(rw.asSlice())?;
                has_pending_jsdoc = false;
            } else {
                emitted.appendSlice(line)?;
                has_pending_jsdoc = false;
            }
        } else if (has_pending_jsdoc) {
            has_pending_jsdoc = false;
            if (pending_jsdoc.has_var_ty) {
                const vty = pending_jsdoc.var_ty.asSlice();
                if (rw := injectVarTypeAnnotation(alloc, line, vty)?) {
                    stats.l1_jsdoc += 1;
                    if (std.mem.eql(u8, vty, "JsVal")) used_jsval = true;
                    emitted.appendSlice(rw.asSlice())?;
                } else {
                    emitted.appendSlice(line)?;
                }
            } else {
                emitted.appendSlice(line)?;
            }
        } else {
            emitted.appendSlice(line)?;
        }

        const prev_depth = brace_depth;
        brace_depth = brace_depth + bd.delta;
        if (brace_depth < 0) brace_depth = 0;

        if (starts_class) {
            if (bd.saw_open) {
                if (brace_depth > prev_depth) class_body_depths.push(brace_depth)?;
            } else {
                pending_class_header = true;
            }
        } else if (pending_class_header && bd.saw_open) {
            pending_class_header = false;
            if (brace_depth > prev_depth) class_body_depths.push(brace_depth)?;
        }
        while (class_body_depths.len > 0 && brace_depth < class_body_depths.items[class_body_depths.len - 1]) {
            * = class_body_depths.pop();
        }

        out_lines.push(emitted.asSlice())?;
        i += 1;
    }

    let final_src = OwnedBytes.init(alloc);
    if (used_jsval) {
        final_src.appendSlice("import { JsVal } from \"cap:js/value\";\n")?;
    }
    let oi: usize = 0;
    while (oi < out_lines.count()) : (oi += 1) {
        final_src.appendSlice(out_lines.get(oi))?;
        final_src.appendByte('\n')?;
    }

    return JsPreprocessResult{
        typed_ts: move final_src,
        stats: stats,
        used_jsval: used_jsval,
    };
}
