// cpc_cp/src/codegen/pattern.cp
// 1:1 lossless port of `cpc/src/codegen/pattern.rs` (analysis, exhaustiveness,
// simple-pattern formatting, auto-ptr capture heuristics, and public entry point
// `emitMatchExpr`). Pattern lowering & switch codegen live in `pattern_emit.cp`
// so both files stay well under 1,450 LOC.

import std from "std";
import {
    OwnedBytes, ManagedVec, ManagedStringMap, RaiiColError,
} from "cap:col";
import { Span, NO_NODE } from "../span.cp";
import {
    Ident, MatchExprId, PatternId, TypeId, ErrorType, ExprId, StmtId,
    Lit, BinaryOp, RangeBound,
} from "../ast.cp";
import { Codegen, CgStr } from "./state.cp";
import { mapTypeToOwned } from "./types_map.cp";
import { escapeZigStringCompat } from "./expr/mod.cp";
import { emitSwitchImpl } from "./pattern_emit.cp";

fn isAsciiDigit(b: u8): bool {
    return b >= '0' && b <= '9';
}

fn isAsciiAlnumOrUnderscore(b: u8): bool {
    return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || isAsciiDigit(b) || b == '_';
}

/// Primary exported entry point (EXACT Contract Signature).
pub fn emitMatchExpr(
    cg: *Codegen,
    match_id: MatchExprId,
    out: *OwnedBytes,
): RaiiColError!void {
    emitSwitchImpl(cg, match_id, true, out)?;
}

/// Emits a `match` / `switch` either in expression position (`is_expr = true`) or
/// statement position (`is_expr = false`).
pub fn emitSwitch(
    cg: *Codegen,
    match_id: MatchExprId,
    is_expr: bool,
    out: *OwnedBytes,
): RaiiColError!void {
    emitSwitchImpl(cg, match_id, is_expr, out)?;
}

pub struct OrEnumCaptureResult {
    pub is_valid: bool = false,
    pub cap: Ident? = null,
}

pub fn extractOrEnumCapture(cg: *Codegen, pats: []const u32): OrEnumCaptureResult {
    if (pats.len == 0) return OrEnumCaptureResult{};
    let caps = ManagedVec<Ident?>.init(cg.alloc);
    let i: usize = 0;
    while (i < pats.len) : (i += 1) {
        switch (cg.pool.getPattern(pats[i])) {
            .Enum => |epid| {
                const ep = cg.pool.getEnumPattern(epid);
                if (ep.fields != null) return OrEnumCaptureResult{};
                if (tp := ep.tuple_pats) {
                    const tids = cg.pool.getIdSlice(tp);
                    if (tids.len != 1) return OrEnumCaptureResult{};
                    switch (cg.pool.getPattern(tids[0])) {
                        .Ident => |id| {
                            caps.push(id) catch return OrEnumCaptureResult{};
                        },
                        else => return OrEnumCaptureResult{},
                    }
                } else {
                    caps.push(null) catch return OrEnumCaptureResult{};
                }
            },
            else => return OrEnumCaptureResult{},
        }
    }
    let all_none = true;
    let k: usize = 0;
    while (k < caps.len) : (k += 1) {
        if (caps.items[k] != null) {
            all_none = false;
            break;
        }
    }
    if (all_none) {
        return OrEnumCaptureResult{ is_valid: true, cap: null };
    }
    if (last_id := caps.items[caps.len - 1]) {
        const last_sym = cg.astIdentText(last_id);
        let prefix_all_none = true;
        let all_match = true;
        let j: usize = 0;
        while (j < caps.len) : (j += 1) {
            if (j + 1 < caps.len && caps.items[j] != null) prefix_all_none = false;
            if (cj := caps.items[j]) {
                if (!std.mem.eql(u8, cg.astIdentText(cj), last_sym)) all_match = false;
            } else {
                all_match = false;
            }
        }
        if (prefix_all_none || all_match) {
            return OrEnumCaptureResult{ is_valid: true, cap: last_id };
        }
    }
    return OrEnumCaptureResult{};
}

pub fn isSimpleLiteralSwitch(cg: *Codegen, match_id: MatchExprId): bool {
    const m = cg.pool.getMatchExpr(match_id);
    const aids = cg.pool.getIdSlice(m.arms);
    if (aids.len == 0) return false;
    let i: usize = 0;
    while (i < aids.len) : (i += 1) {
        const arm = cg.pool.getMatchArm(aids[i]);
        if (arm.guard != NO_NODE || arm.pat == NO_NODE) return false;
        switch (cg.pool.getPattern(arm.pat)) {
            .Lit, .Wildcard, .Range, .Expr, .Type, .Ident => {},
            .Enum => |epid| {
                const ep = cg.pool.getEnumPattern(epid);
                if (ep.fields != null) return false;
                if (tp := ep.tuple_pats) {
                    const tids = cg.pool.getIdSlice(tp);
                    if (tids.len != 1) return false;
                    const is_id = switch (cg.pool.getPattern(tids[0])) { .Ident => true, else => false };
                    if (!is_id) return false;
                }
            },
            .Or => |or_range| {
                const pids = cg.pool.getIdSlice(or_range);
                if (extractOrEnumCapture(cg, pids).is_valid) continue;
                let j: usize = 0;
                while (j < pids.len) : (j += 1) {
                    switch (cg.pool.getPattern(pids[j])) {
                        .Lit, .Range, .Expr, .Type, .Ident => {},
                        .Enum => |epid| {
                            const ep = cg.pool.getEnumPattern(epid);
                            if (ep.fields != null || ep.tuple_pats != null) return false;
                        },
                        else => return false,
                    }
                }
            },
            else => return false,
        }
    }
    return true;
}

fn pushUniqueCgStr(cg: *Codegen, out: *ManagedVec<CgStr>, s: []const u8): RaiiColError!void {
    let i: usize = 0;
    while (i < out.len) : (i += 1) {
        if (std.mem.eql(u8, cg.strSlice(out.items[i]), s)) return;
    }
    out.push(cg.internStr(s)?)?;
}

pub fn collectErrVariantsForType(
    cg: *Codegen,
    err_ty: ErrorType,
    out: *ManagedVec<CgStr>,
): RaiiColError!void {
    switch (err_ty) {
        .Named => |id| {
            const sym = cg.astIdentText(id);
            if (eid := cg.enum_defs.get(sym)) {
                const vids = cg.pool.getIdSlice(cg.pool.getEnum(eid).variants);
                let i: usize = 0;
                while (i < vids.len) : (i += 1) {
                    pushUniqueCgStr(cg, out, cg.astIdentText(cg.pool.getEnumVariant(vids[i]).ident))?;
                }
            } else if (esid := cg.error_sets.get(sym)) {
                const vids = cg.pool.getIdSlice(cg.pool.getErrorSet(esid).variants);
                let i: usize = 0;
                while (i < vids.len) : (i += 1) {
                    pushUniqueCgStr(cg, out, cg.astIdentText(cg.pool.getIdent(vids[i])))?;
                }
            }
        },
        .AnonSet => |range| {
            const ids = cg.pool.getIdSlice(range);
            let i: usize = 0;
            while (i < ids.len) : (i += 1) {
                pushUniqueCgStr(cg, out, cg.astIdentText(cg.pool.getIdent(ids[i])))?;
            }
        },
        .Union => |range| {
            const ids = cg.pool.getIdSlice(range);
            let i: usize = 0;
            while (i < ids.len) : (i += 1) {
                const id = cg.pool.getIdent(ids[i]);
                const sym = cg.astIdentText(id);
                if (std.mem.startsWith(u8, sym, "error{") && sym[sym.len - 1] == '}') {
                    const inner = sym[6 .. sym.len - 1];
                    let start: usize = 0;
                    let k: usize = 0;
                    while (k <= inner.len) : (k += 1) {
                        if (k == inner.len || inner[k] == ',') {
                            const item = std.mem.trim(u8, inner[start..k], " \t\r\n");
                            start = k + 1;
                            if (item.len > 0) pushUniqueCgStr(cg, out, item)?;
                        }
                    }
                } else {
                    collectErrVariantsForType(cg, ErrorType{ Named: id }, out)?;
                }
            }
        },
        else => {},
    }
}

pub fn vecContainsStr(cg: *Codegen, list: *ManagedVec<CgStr>, s: []const u8): bool {
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        if (std.mem.eql(u8, cg.strSlice(list.items[i]), s)) return true;
    }
    return false;
}

pub fn collectCoveredErrVariants(
    cg: *Codegen,
    pat_id: PatternId,
    known_variants: *ManagedVec<CgStr>,
    covered: *ManagedStringMap<u8>,
    has_err_catchall: *bool,
): RaiiColError!void {
    if (pat_id == NO_NODE) return;
    switch (cg.pool.getPattern(pat_id)) {
        .Wildcard => { has_err_catchall.* = true; },
        .Ident => |id| {
            const sym = cg.astIdentText(id);
            if (vecContainsStr(cg, known_variants, sym)) {
                covered.put(sym, 1)?;
            } else {
                has_err_catchall.* = true;
            }
        },
        .Enum => |epid| {
            const ep = cg.pool.getEnumPattern(epid);
            const vname = cg.astIdentText(ep.variant_name);
            if (vname.len == 0) {
                has_err_catchall.* = true;
            } else {
                covered.put(vname, 1)?;
            }
        },
        .Tuple, .Object, .TypeMatch => { has_err_catchall.* = true; },
        .Or => |or_range| {
            const pids = cg.pool.getIdSlice(or_range);
            let i: usize = 0;
            while (i < pids.len) : (i += 1) {
                collectCoveredErrVariants(cg, pids[i], known_variants, covered, has_err_catchall)?;
            }
        },
        .Binding => |bp| {
            collectCoveredErrVariants(cg, bp.subpat, known_variants, covered, has_err_catchall)?;
        },
        else => {},
    }
}

pub fn checkSwitchExhaustiveness(
    cg: *Codegen,
    match_id: MatchExprId,
    disc_cp_ty: TypeId,
): RaiiColError!void {
    if (cg.is_lib_mode || disc_cp_ty == NO_NODE) return;
    const m = cg.pool.getMatchExpr(match_id);
    const aids = cg.pool.getIdSlice(m.arms);
    let ai: usize = 0;
    while (ai < aids.len) : (ai += 1) {
        const arm = cg.pool.getMatchArm(aids[ai]);
        if (arm.guard == NO_NODE && arm.pat != NO_NODE) {
            switch (cg.pool.getPattern(arm.pat)) {
                .Wildcard => { return; },
                else => {},
            }
        }
    }

    switch (cg.pool.getType(disc_cp_ty)) {
        .ResultType => |rt| {
            const is_opt = rt.ok_ty != NO_NODE && switch (cg.pool.getType(rt.ok_ty)) { .Optional => true, else => false };
            let has_ok_catchall = false;
            let has_null = false;
            let has_err_catchall = false;
            let req_vars = ManagedVec<CgStr>.init(cg.alloc);
            collectErrVariantsForType(cg, rt.err_ty, &req_vars)?;
            let covered = ManagedStringMap<u8>.init(cg.alloc);

            let i: usize = 0;
            while (i < aids.len) : (i += 1) {
                const arm = cg.pool.getMatchArm(aids[i]);
                if (arm.guard != NO_NODE || arm.pat == NO_NODE) continue;
                switch (cg.pool.getPattern(arm.pat)) {
                    .Wildcard => { return; },
                    .Null => { has_null = true; },
                    .Err => |inner| collectCoveredErrVariants(cg, inner, &req_vars, &covered, &has_err_catchall)?,
                    .Enum => |epid| {
                        const ep = cg.pool.getEnumPattern(epid);
                        const en = cg.astIdentText(ep.enum_name);
                        const vn = cg.astIdentText(ep.variant_name);
                        if (vecContainsStr(cg, &req_vars, vn) || std.mem.eql(u8, en, "err") || std.mem.eql(u8, en, "error")) {
                            covered.put(vn, 1)?;
                        }
                    },
                    .Ident => { has_ok_catchall = true; },
                    .Or => |or_range| {
                        const pids = cg.pool.getIdSlice(or_range);
                        let j: usize = 0;
                        while (j < pids.len) : (j += 1) {
                            switch (cg.pool.getPattern(pids[j])) {
                                .Null => { has_null = true; },
                                .Err => |inner| collectCoveredErrVariants(cg, inner, &req_vars, &covered, &has_err_catchall)?,
                                .Enum => |epid| {
                                    const ep = cg.pool.getEnumPattern(epid);
                                    const en = cg.astIdentText(ep.enum_name);
                                    const vn = cg.astIdentText(ep.variant_name);
                                    if (vecContainsStr(cg, &req_vars, vn) || std.mem.eql(u8, en, "err") || std.mem.eql(u8, en, "error")) {
                                        covered.put(vn, 1)?;
                                    }
                                },
                                .Ident => { has_ok_catchall = true; },
                                else => {},
                            }
                        }
                    },
                    else => {},
                }
            }
            if (is_opt && !has_null) {
                cg.reportErrorAt(m.span, "Non-exhaustive switch on '?T ! E': missing 'null' branch (or '*' wildcard)")?;
            }
            if (!has_err_catchall) {
                if (req_vars.len == 0) {
                    cg.reportErrorAt(m.span, "Non-exhaustive switch on 'T ! E': missing 'Err(e)' branch (or '*' wildcard)")?;
                } else {
                    let missing = OwnedBytes.init(cg.alloc);
                    let ri: usize = 0;
                    while (ri < req_vars.len) : (ri += 1) {
                        const vn = cg.strSlice(req_vars.items[ri]);
                        if (!covered.contains(vn)) {
                            if (!missing.isEmpty()) missing.appendSlice(", ")?;
                            missing.appendSlice(vn)?;
                        }
                    }
                    if (!missing.isEmpty()) {
                        let msg = OwnedBytes.init(cg.alloc);
                        msg.appendFmt("Non-exhaustive switch: missing error variant(s): {s}", .{missing.asSlice()})?;
                        cg.reportErrorAt(m.span, msg.asSlice())?;
                    }
                }
            }
            const ok_is_void = rt.ok_ty != NO_NODE && switch (cg.pool.getType(rt.ok_ty)) { .Void => true, else => false };
            if (!has_ok_catchall && !ok_is_void) {
                let has_any_ok = false;
                let k: usize = 0;
                while (k < aids.len) : (k += 1) {
                    const p = cg.pool.getMatchArm(aids[k]).pat;
                    if (p != NO_NODE) {
                        switch (cg.pool.getPattern(p)) {
                            .Null, .Err, .Wildcard => {},
                            else => { has_any_ok = true; break; },
                        }
                    }
                }
                if (!has_any_ok) {
                    cg.reportErrorAt(m.span, "Non-exhaustive switch on 'T ! E': missing success branch")?;
                }
            }
        },
        .Optional => {
            let has_null = false;
            let i: usize = 0;
            while (i < aids.len) : (i += 1) {
                const arm = cg.pool.getMatchArm(aids[i]);
                if (arm.guard == NO_NODE && arm.pat != NO_NODE) {
                    switch (cg.pool.getPattern(arm.pat)) {
                        .Null => { has_null = true; break; },
                        else => {},
                    }
                }
            }
            if (!has_null) {
                cg.reportErrorAt(m.span, "Non-exhaustive switch on optional '?T': missing 'null' branch (or '*' wildcard)")?;
            }
        },
        .Ref => |ename| {
            const sym = cg.astIdentText(ename);
            let req_vars = ManagedVec<CgStr>.init(cg.alloc);
            if (eid := cg.enum_defs.get(sym)) {
                const vids = cg.pool.getIdSlice(cg.pool.getEnum(eid).variants);
                let vi: usize = 0;
                while (vi < vids.len) : (vi += 1) {
                    req_vars.push(cg.internStr(cg.astIdentText(cg.pool.getEnumVariant(vids[vi]).ident))?)?;
                }
            } else if (esid := cg.error_sets.get(sym)) {
                const vids = cg.pool.getIdSlice(cg.pool.getErrorSet(esid).variants);
                let vi: usize = 0;
                while (vi < vids.len) : (vi += 1) {
                    req_vars.push(cg.internStr(cg.astIdentText(cg.pool.getIdent(vids[vi])))?)?;
                }
            }
            if (req_vars.len > 0) {
                let covered = ManagedStringMap<u8>.init(cg.alloc);
                let has_catchall = false;
                let i: usize = 0;
                while (i < aids.len) : (i += 1) {
                    const arm = cg.pool.getMatchArm(aids[i]);
                    if (arm.guard == NO_NODE) {
                        collectCoveredErrVariants(cg, arm.pat, &req_vars, &covered, &has_catchall)?;
                    }
                }
                if (!has_catchall) {
                    let missing = OwnedBytes.init(cg.alloc);
                    let ri: usize = 0;
                    while (ri < req_vars.len) : (ri += 1) {
                        const vn = cg.strSlice(req_vars.items[ri]);
                        if (!covered.contains(vn)) {
                            if (!missing.isEmpty()) missing.appendSlice(", ")?;
                            missing.appendSlice(vn)?;
                        }
                    }
                    if (!missing.isEmpty()) {
                        let msg = OwnedBytes.init(cg.alloc);
                        msg.appendFmt("Non-exhaustive switch on enum '{s}': missing variant(s): {s}", .{ sym, missing.asSlice() })?;
                        cg.reportErrorAt(m.span, msg.asSlice())?;
                    }
                }
            }
        },
        else => {},
    }
}

pub fn formatSimpleExpr(cg: *Codegen, expr_id: ExprId, out: *OwnedBytes): RaiiColError!void {
    if (expr_id == NO_NODE) return;
    switch (cg.pool.getExpr(expr_id)) {
        .Ident => |id| out.appendSlice(cg.astIdentText(id))?,
        .Lit => |lit| {
            switch (lit) {
                .Str => |sr| {
                    out.appendByte('"')?;
                    escapeZigStringCompat(cg.astStrText(sr), out)?;
                    out.appendByte('"')?;
                },
                .Int => |v| out.appendFmt("{d}", .{v})?,
                .Float => |fv| out.appendFmt("{d}", .{fv})?,
                .Bool => |b| out.appendSlice(if (b) "true" else "false")?,
                else => {},
            }
        },
        .Member => |mid| {
            const m = cg.pool.getMemberExpr(mid);
            formatSimpleExpr(cg, m.obj, out)?;
            out.appendByte('.')?;
            out.appendSlice(cg.astIdentText(m.prop))?;
        },
        .Builtin => |b| {
            out.appendSlice(cg.astStrText(b.name))?;
            out.appendByte('(')?;
            const aids = cg.pool.getIdSlice(b.args);
            let i: usize = 0;
            while (i < aids.len) : (i += 1) {
                if (i > 0) out.appendSlice(", ")?;
                formatSimpleExpr(cg, aids[i], out)?;
            }
            out.appendByte(')')?;
        },
        else => {},
    }
}

fn appendRangeBound(cg: *Codegen, rb: RangeBound, sub_one: bool, out: *OwnedBytes): RaiiColError!void {
    switch (rb) {
        .Int => |v| {
            const eff = if (sub_one) (if (v > -170141183460469231731687303715884105727) v - 1 else v) else v;
            out.appendFmt("{d}", .{eff})?;
        },
        .Ident => |id| out.appendSlice(cg.astIdentText(id))?,
        .NegIdent => |id| out.appendFmt("-{s}", .{cg.astIdentText(id)})?,
    }
}

pub fn formatSimplePat(
    cg: *Codegen,
    pat_id: PatternId,
    has_else: *bool,
    out: *OwnedBytes,
): RaiiColError!void {
    if (pat_id == NO_NODE) {
        has_else.* = true;
        out.appendSlice("else")?;
        return;
    }
    switch (cg.pool.getPattern(pat_id)) {
        .Expr => |eid| formatSimpleExpr(cg, eid, out)?,
        .Lit => |lit| {
            switch (lit) {
                .Int => |v| {
                    if (v >= 32 && v <= 126) {
                        const ch = v as u8;
                        if (ch == '\'') {
                            out.appendSlice("'\\''")?;
                        } else if (ch == '\\') {
                            out.appendSlice("'\\\\'")?;
                        } else {
                            out.appendByte('\'')?;
                            out.appendByte(ch)?;
                            out.appendByte('\'')?;
                        }
                    } else {
                        out.appendFmt("{d}", .{v})?;
                    }
                },
                .Float => |fv| out.appendFmt("{d}", .{fv})?,
                .Str => |sr| {
                    out.appendByte('"')?;
                    escapeZigStringCompat(cg.astStrText(sr), out)?;
                    out.appendByte('"')?;
                },
                .Bool => |b| out.appendSlice(if (b) "true" else "false")?,
                else => {
                    has_else.* = true;
                    out.appendSlice("else")?;
                },
            }
        },
        .Range => |rpid| {
            const rp = cg.pool.getRangePattern(rpid);
            appendRangeBound(cg, rp.start, false, out)?;
            out.appendSlice("...")?;
            appendRangeBound(cg, rp.end, !rp.inclusive, out)?;
        },
        .Or => |or_range| {
            const pids = cg.pool.getIdSlice(or_range);
            let i: usize = 0;
            while (i < pids.len) : (i += 1) {
                if (i > 0) out.appendSlice(", ")?;
                formatSimplePat(cg, pids[i], has_else, out)?;
            }
        },
        .Wildcard => {
            has_else.* = true;
            out.appendSlice("else")?;
        },
        .Ident => |id| {
            const sym = cg.astIdentText(id);
            if (std.mem.eql(u8, sym, "_") || std.mem.eql(u8, sym, "else")) {
                has_else.* = true;
                out.appendSlice("else")?;
            } else {
                out.appendSlice(sym)?;
            }
        },
        .Enum => |epid| {
            const ep = cg.pool.getEnumPattern(epid);
            const simple_tup = if (tp := ep.tuple_pats) blk: {
                const tids = cg.pool.getIdSlice(tp);
                break :blk tids.len == 1 && switch (cg.pool.getPattern(tids[0])) { .Ident => true, else => false };
            } else true;
            if (ep.fields == null && simple_tup) {
                const en = cg.astIdentText(ep.enum_name);
                const vn = cg.astIdentText(ep.variant_name);
                if (en.len == 0) {
                    out.appendFmt(".{s}", .{vn})?;
                } else if (std.mem.eql(u8, en, "err") || std.mem.eql(u8, en, "error")) {
                    out.appendFmt("error.{s}", .{vn})?;
                } else {
                    out.appendFmt("{s}.{s}", .{ en, vn })?;
                }
            } else {
                has_else.* = true;
                out.appendSlice("else")?;
            }
        },
        else => {
            has_else.* = true;
            out.appendSlice("else")?;
        },
    }
}

pub fn collectPatVariants(
    cg: *Codegen,
    pat_id: PatternId,
    set: *ManagedStringMap<u8>,
): RaiiColError!void {
    if (pat_id == NO_NODE) return;
    switch (cg.pool.getPattern(pat_id)) {
        .Enum => |epid| {
            const ep = cg.pool.getEnumPattern(epid);
            if (ep.fields == null) {
                set.put(cg.astIdentText(ep.variant_name), 1)?;
            }
        },
        .Or => |or_range| {
            const pids = cg.pool.getIdSlice(or_range);
            let i: usize = 0;
            while (i < pids.len) : (i += 1) {
                collectPatVariants(cg, pids[i], set)?;
            }
        },
        else => {},
    }
}

pub fn patternContainsType(cg: *Codegen, pat_id: PatternId): bool {
    if (pat_id == NO_NODE) return false;
    switch (cg.pool.getPattern(pat_id)) {
        .Type => return true,
        .Or => |or_range| {
            const pids = cg.pool.getIdSlice(or_range);
            let i: usize = 0;
            while (i < pids.len) : (i += 1) {
                if (patternContainsType(cg, pids[i])) return true;
            }
            return false;
        },
        else => return false,
    }
}

pub fn formatTypeSwitchCond(
    cg: *Codegen,
    pat_id: PatternId,
    disc_expr: []const u8,
    out: *OwnedBytes,
): RaiiColError!bool {
    if (pat_id == NO_NODE) return false;
    switch (cg.pool.getPattern(pat_id)) {
        .Type => |ty| {
            let m = mapTypeToOwned(cg, ty)?;
            out.appendFmt("({s} == {s})", .{ disc_expr, m.asSlice() })?;
            return true;
        },
        .Wildcard => return false,
        .Ident => |id| {
            const sym = cg.astIdentText(id);
            if (std.mem.eql(u8, sym, "_") || std.mem.eql(u8, sym, "else")) return false;
            out.appendFmt("({s} == {s})", .{ disc_expr, sym })?;
            return true;
        },
        .Enum => |epid| {
            const ep = cg.pool.getEnumPattern(epid);
            if (ep.fields != null || ep.tuple_pats != null) return false;
            const en = cg.astIdentText(ep.enum_name);
            const vn = cg.astIdentText(ep.variant_name);
            if (en.len == 0) {
                out.appendFmt("({s} == .{s})", .{ disc_expr, vn })?;
            } else {
                out.appendFmt("({s} == {s}.{s})", .{ disc_expr, en, vn })?;
            }
            return true;
        },
        .Or => |or_range| {
            const pids = cg.pool.getIdSlice(or_range);
            if (pids.len == 0) return false;
            let parts = OwnedBytes.init(cg.alloc);
            let i: usize = 0;
            while (i < pids.len) : (i += 1) {
                if (i > 0) parts.appendSlice(" or ")?;
                if (!formatTypeSwitchCond(cg, pids[i], disc_expr, &parts)?) return false;
            }
            out.appendFmt("({s})", .{parts.asSlice()})?;
            return true;
        },
        .Expr => |eid| {
            let ec = OwnedBytes.init(cg.alloc);
            formatSimpleExpr(cg, eid, &ec)?;
            out.appendFmt("({s} == {s})", .{ disc_expr, ec.asSlice() })?;
            return true;
        },
        else => return false,
    }
}

fn markUintCovered(covered: *[256]u8, v: i128, max_val: u64) {
    if (v >= 0 && (v as u64) <= max_val && (v as usize) < 256) {
        covered[v as usize] = 1;
    }
}

fn collectCoveredUintValues(cg: *Codegen, pat_id: PatternId, max_val: u64, covered: *[256]u8) {
    if (pat_id == NO_NODE) return;
    switch (cg.pool.getPattern(pat_id)) {
        .Lit => |l| {
            switch (l) {
                .Int => |v| markUintCovered(covered, v, max_val),
                else => {},
            }
        },
        .Expr => |eid| {
            if (eid != NO_NODE) {
                switch (cg.pool.getExpr(eid)) {
                    .Lit => |l| {
                        switch (l) {
                            .Int => |v| markUintCovered(covered, v, max_val),
                            else => {},
                        }
                    },
                    else => {},
                }
            }
        },
        .Range => |rpid| {
            const rp = cg.pool.getRangePattern(rpid);
            let s_val: i128 = 0;
            let e_val: i128 = -1;
            switch (rp.start) {
                .Int => |s| { s_val = s; },
                else => { return; },
            }
            switch (rp.end) {
                .Int => |e| { e_val = if (rp.inclusive) e else e - 1; },
                else => { return; },
            }
            if (s_val <= e_val && e_val >= 0) {
                let cur = if (s_val < 0) 0 else (s_val as u64);
                const hi = if ((e_val as u64) > max_val) max_val else (e_val as u64);
                while (cur <= hi) : (cur += 1) {
                    if ((cur as usize) < 256) covered[cur as usize] = 1;
                }
            }
        },
        .Or => |or_range| {
            const pids = cg.pool.getIdSlice(or_range);
            let i: usize = 0;
            while (i < pids.len) : (i += 1) {
                collectCoveredUintValues(cg, pids[i], max_val, covered);
            }
        },
        else => {},
    }
}

fn collectCoveredBoolValues(cg: *Codegen, pat_id: PatternId, has_true: *bool, has_false: *bool) {
    if (pat_id == NO_NODE) return;
    switch (cg.pool.getPattern(pat_id)) {
        .Lit => |l| {
            switch (l) {
                .Bool => |b| { if (b) has_true.* = true else has_false.* = true; },
                else => {},
            }
        },
        .Expr => |eid| {
            if (eid != NO_NODE) {
                switch (cg.pool.getExpr(eid)) {
                    .Lit => |l| {
                        switch (l) {
                            .Bool => |b| { if (b) has_true.* = true else has_false.* = true; },
                            else => {},
                        }
                    },
                    else => {},
                }
            }
        },
        .Or => |or_range| {
            const pids = cg.pool.getIdSlice(or_range);
            let i: usize = 0;
            while (i < pids.len) : (i += 1) {
                collectCoveredBoolValues(cg, pids[i], has_true, has_false);
            }
        },
        else => {},
    }
}

pub fn isExhaustiveSmallIntOrBool(cg: *Codegen, match_id: MatchExprId, disc_cp_ty: TypeId): bool {
    if (disc_cp_ty == NO_NODE) return false;
    let ty = disc_cp_ty;
    let guard: usize = 0;
    while (ty != NO_NODE && guard < 12) : (guard += 1) {
        switch (cg.pool.getType(ty)) {
            .BorrowType => |bt| { ty = bt.inner; },
            .Aligned => |al| { ty = al.inner; },
            else => break,
        }
    }
    if (ty == NO_NODE) return false;
    const aids = cg.pool.getIdSlice(cg.pool.getMatchExpr(match_id).arms);

    let is_bool = false;
    let bits: u32 = 0;
    switch (cg.pool.getType(ty)) {
        .Bool => { is_bool = true; },
        .U8 => { bits = 8; },
        .Ref => |id| {
            const sym = cg.astIdentText(id);
            if (std.mem.eql(u8, sym, "bool")) {
                is_bool = true;
            } else if (sym.len >= 2 && sym[0] == 'u') {
                const rest = sym[1..];
                if (rest.len == 1 && isAsciiDigit(rest[0])) {
                    const b = (rest[0] - '0') as u32;
                    if (b >= 1 && b <= 8) bits = b;
                }
            }
        },
        else => return false,
    }

    if (is_bool) {
        let has_t = false;
        let has_f = false;
        let i: usize = 0;
        while (i < aids.len) : (i += 1) {
            const arm = cg.pool.getMatchArm(aids[i]);
            if (arm.guard == NO_NODE) collectCoveredBoolValues(cg, arm.pat, &has_t, &has_f);
        }
        return has_t && has_f;
    }
    if (bits >= 1 && bits <= 8) {
        const total: usize = (@as(usize, 1)) << (bits as u6);
        const max_val = (total - 1) as u64;
        let covered: [256]u8 = [0; 256];
        let i: usize = 0;
        while (i < aids.len) : (i += 1) {
            const arm = cg.pool.getMatchArm(aids[i]);
            if (arm.guard == NO_NODE) collectCoveredUintValues(cg, arm.pat, max_val, &covered);
        }
        let count: usize = 0;
        let c: usize = 0;
        while (c < total) : (c += 1) {
            if (covered[c] != 0) count += 1;
        }
        return count == total;
    }
    return false;
}

pub fn isSwitchArmTailValueExpr(cg: *Codegen, eid: ExprId): bool {
    if (eid == NO_NODE) return false;
    switch (cg.pool.getExpr(eid)) {
        .Bin => |b| {
            if (b.op == BinaryOp.Assign) return false;
            if (b.op == BinaryOp.LogicalOr && b.right != NO_NODE) {
                switch (cg.pool.getExpr(b.right)) {
                    .Continue, .Break, .Return => return false,
                    else => {},
                }
            }
            return true;
        },
        .LabeledBreak, .LabeledContinue, .Break, .Continue, .Return, .Zig => return false,
        else => return true,
    }
}

pub fn returnsBorrowedView(cg: *Codegen, ty_id: TypeId): bool {
    if (ty_id == NO_NODE) return false;
    switch (cg.pool.getType(ty_id)) {
        .Array, .String, .CStr, .BorrowType, .RawPtr,
        .ManyRawPtr, .CPtr, .SentinelPtr, .SentinelSlice => return true,
        .Ref => |id| {
            const sym = cg.astIdentText(id);
            return std.mem.eql(u8, sym, "string")
                || std.mem.eql(u8, sym, "cstring")
                || (sym.len > 0 && (sym[0] == '[' || sym[0] == '*'));
        },
        .Optional => |inner| return returnsBorrowedView(cg, inner),
        .ErrorUnion => |inner| return returnsBorrowedView(cg, inner),
        .ResultType => |rt| return returnsBorrowedView(cg, rt.ok_ty),
        else => return false,
    }
}

pub fn isValueContainerPayload(cg: *Codegen, ty_id: TypeId): bool {
    if (ty_id == NO_NODE) return false;
    switch (cg.pool.getType(ty_id)) {
        .FixedArray, .Object => return true,
        .Ref => |id| {
            if (returnsBorrowedView(cg, ty_id)) return false;
            const sym = cg.astIdentText(id);
            const scalars: [22]([]const u8) = [
                "u8", "i8", "u16", "i16", "u32", "i32", "u64", "i64",
                "u128", "i128", "usize", "isize", "f16", "f32", "f64", "f128",
                "bool", "void", "anyerror", "type", "comptime_int", "comptime_float",
            ];
            let i: usize = 0;
            while (i < scalars.len) : (i += 1) {
                if (std.mem.eql(u8, sym, scalars[i])) return false;
            }
            if (eid := cg.enum_defs.get(sym)) {
                const vids = cg.pool.getIdSlice(cg.pool.getEnum(eid).variants);
                let is_pure = true;
                let vi: usize = 0;
                while (vi < vids.len) : (vi += 1) {
                    const v = cg.pool.getEnumVariant(vids[vi]);
                    if (v.fields != null || v.tuple_type != NO_NODE || v.from_err != null) {
                        is_pure = false;
                        break;
                    }
                }
                if (is_pure) return false;
            }
            return true;
        },
        else => return false,
    }
}

pub fn lookupSelfVariantPayloadTy(cg: *Codegen, variant_name: []const u8): TypeId {
    if (cg.current_class_name.isEmpty()) return NO_NODE;
    const c = cg.strSlice(cg.current_class_name);
    if (cid := cg.class_defs.get(c)) {
        const fids = cg.pool.getIdSlice(cg.pool.getClass(cid).fields);
        let i: usize = 0;
        while (i < fids.len) : (i += 1) {
            const f = cg.pool.getField(fids[i]);
            if (std.mem.eql(u8, cg.astIdentText(f.ident), variant_name)) return f.ty;
        }
    }
    if (eid := cg.enum_defs.get(c)) {
        const vids = cg.pool.getIdSlice(cg.pool.getEnum(eid).variants);
        let i: usize = 0;
        while (i < vids.len) : (i += 1) {
            const v = cg.pool.getEnumVariant(vids[i]);
            if (std.mem.eql(u8, cg.astIdentText(v.ident), variant_name) && v.tuple_type != NO_NODE) {
                return v.tuple_type;
            }
        }
    }
    return NO_NODE;
}

fn codeContainsWord(code: []const u8, word: []const u8): bool {
    if (word.len == 0 || code.len < word.len) return false;
    let pos: usize = 0;
    while (pos + word.len <= code.len) {
        const found = std.mem.indexOfPos(u8, code, pos, word) orelse return false;
        const left_ok = found == 0 || !isAsciiAlnumOrUnderscore(code[found - 1]);
        const end = found + word.len;
        const right_ok = end == code.len || !isAsciiAlnumOrUnderscore(code[end]);
        if (left_ok && right_ok) return true;
        pos = found + 1;
    }
    return false;
}

fn walkCaptureUsageExpr(cg: *Codegen, eid: ExprId, name: []const u8, has_deref: *bool, has_bare: *bool) {
    if (eid == NO_NODE) return;
    switch (cg.pool.getExpr(eid)) {
        .Ident => |id| {
            if (std.mem.eql(u8, cg.astIdentText(id), name)) has_bare.* = true;
        },
        .Slice => |s| {
            if (s.obj != NO_NODE && switch (cg.pool.getExpr(s.obj)) { .Ident => |id| std.mem.eql(u8, cg.astIdentText(id), name), else => false }) {
                has_deref.* = true;
            } else {
                walkCaptureUsageExpr(cg, s.obj, name, has_deref, has_bare);
            }
            walkCaptureUsageExpr(cg, s.start, name, has_deref, has_bare);
            walkCaptureUsageExpr(cg, s.end, name, has_deref, has_bare);
        },
        .Index => |idx| {
            if (idx.obj != NO_NODE && switch (cg.pool.getExpr(idx.obj)) { .Ident => |id| std.mem.eql(u8, cg.astIdentText(id), name), else => false }) {
                has_deref.* = true;
            } else {
                walkCaptureUsageExpr(cg, idx.obj, name, has_deref, has_bare);
            }
            walkCaptureUsageExpr(cg, idx.index, name, has_deref, has_bare);
        },
        .Member => |mid| {
            const m = cg.pool.getMemberExpr(mid);
            if (m.obj != NO_NODE && switch (cg.pool.getExpr(m.obj)) { .Ident => |id| std.mem.eql(u8, cg.astIdentText(id), name), else => false }) {
                has_deref.* = true;
            } else {
                walkCaptureUsageExpr(cg, m.obj, name, has_deref, has_bare);
            }
        },
        .OptMember => |mid| {
            const m = cg.pool.getMemberExpr(mid);
            if (m.obj != NO_NODE && switch (cg.pool.getExpr(m.obj)) { .Ident => |id| std.mem.eql(u8, cg.astIdentText(id), name), else => false }) {
                has_deref.* = true;
            } else {
                walkCaptureUsageExpr(cg, m.obj, name, has_deref, has_bare);
            }
        },
        .Call => |c| {
            walkCaptureUsageExpr(cg, c.callee, name, has_deref, has_bare);
            const aids = cg.pool.getIdSlice(c.args);
            let i: usize = 0;
            while (i < aids.len) : (i += 1) walkCaptureUsageExpr(cg, aids[i], name, has_deref, has_bare);
        },
        .OptCall => |c| {
            walkCaptureUsageExpr(cg, c.callee, name, has_deref, has_bare);
            const aids = cg.pool.getIdSlice(c.args);
            let i: usize = 0;
            while (i < aids.len) : (i += 1) walkCaptureUsageExpr(cg, aids[i], name, has_deref, has_bare);
        },
        .New => |c| {
            walkCaptureUsageExpr(cg, c.callee, name, has_deref, has_bare);
            const aids = cg.pool.getIdSlice(c.args);
            let i: usize = 0;
            while (i < aids.len) : (i += 1) walkCaptureUsageExpr(cg, aids[i], name, has_deref, has_bare);
        },
        .Bin => |b| {
            walkCaptureUsageExpr(cg, b.left, name, has_deref, has_bare);
            walkCaptureUsageExpr(cg, b.right, name, has_deref, has_bare);
        },
        .Deref => |i| walkCaptureUsageExpr(cg, i, name, has_deref, has_bare),
        .Unwrap => |i| walkCaptureUsageExpr(cg, i, name, has_deref, has_bare),
        .BitNot => |i| walkCaptureUsageExpr(cg, i, name, has_deref, has_bare),
        .Neg => |i| walkCaptureUsageExpr(cg, i, name, has_deref, has_bare),
        .ComptimeExpr => |i| walkCaptureUsageExpr(cg, i, name, has_deref, has_bare),
        .Question => |i| walkCaptureUsageExpr(cg, i, name, has_deref, has_bare),
        .ErrWrap => |i| walkCaptureUsageExpr(cg, i, name, has_deref, has_bare),
        .BoxNew => |i| walkCaptureUsageExpr(cg, i, name, has_deref, has_bare),
        .Await => |i| walkCaptureUsageExpr(cg, i, name, has_deref, has_bare),
        .Move => |i| walkCaptureUsageExpr(cg, i, name, has_deref, has_bare),
        .Borrow => |b| walkCaptureUsageExpr(cg, b.expr, name, has_deref, has_bare),
        .ReflectOf => |ro| walkCaptureUsageExpr(cg, ro.expr, name, has_deref, has_bare),
        .Cast => |c| walkCaptureUsageExpr(cg, c.expr, name, has_deref, has_bare),
        .QuestionFallback => |qf| {
            walkCaptureUsageExpr(cg, qf.expr, name, has_deref, has_bare);
            walkCaptureUsageExpr(cg, qf.fallback, name, has_deref, has_bare);
        },
        .NullCoalesce => |nc| {
            walkCaptureUsageExpr(cg, nc.left, name, has_deref, has_bare);
            walkCaptureUsageExpr(cg, nc.right, name, has_deref, has_bare);
        },
        .If => |if_id| {
            const i = cg.pool.getIfExpr(if_id);
            walkCaptureUsageExpr(cg, i.cond, name, has_deref, has_bare);
            walkCaptureUsageExpr(cg, i.cons, name, has_deref, has_bare);
            walkCaptureUsageExpr(cg, i.alt, name, has_deref, has_bare);
        },
        .Builtin => |b| {
            const aids = cg.pool.getIdSlice(b.args);
            let i: usize = 0;
            while (i < aids.len) : (i += 1) walkCaptureUsageExpr(cg, aids[i], name, has_deref, has_bare);
        },
        .Array => |elems| {
            const eids = cg.pool.getIdSlice(elems);
            let i: usize = 0;
            while (i < eids.len) : (i += 1) walkCaptureUsageExpr(cg, eids[i], name, has_deref, has_bare);
        },
        .Object => |fs| {
            const fids = cg.pool.getIdSlice(fs);
            let i: usize = 0;
            while (i < fids.len) : (i += 1) walkCaptureUsageExpr(cg, cg.pool.getObjectField(fids[i]).val, name, has_deref, has_bare);
        },
        .Dict => |fs| {
            const fids = cg.pool.getIdSlice(fs);
            let i: usize = 0;
            while (i < fids.len) : (i += 1) walkCaptureUsageExpr(cg, cg.pool.getObjectField(fids[i]).val, name, has_deref, has_bare);
        },
        .EnumInit => |eiid| {
            const ei = cg.pool.getEnumInit(eiid);
            if (fr := ei.fields) {
                const fids = cg.pool.getIdSlice(fr);
                let i: usize = 0;
                while (i < fids.len) : (i += 1) walkCaptureUsageExpr(cg, cg.pool.getEnumInitField(fids[i]).val, name, has_deref, has_bare);
            }
            if (tr := ei.tuple_args) {
                const tids = cg.pool.getIdSlice(tr);
                let i: usize = 0;
                while (i < tids.len) : (i += 1) walkCaptureUsageExpr(cg, tids[i], name, has_deref, has_bare);
            }
        },
        .Unsafe => |b| {
            const sids = cg.pool.getIdSlice(b.body);
            let i: usize = 0;
            while (i < sids.len) : (i += 1) walkCaptureUsageStmt(cg, sids[i], name, has_deref, has_bare);
        },
        .Comptime => |b| {
            const sids = cg.pool.getIdSlice(b.body);
            let i: usize = 0;
            while (i < sids.len) : (i += 1) walkCaptureUsageStmt(cg, sids[i], name, has_deref, has_bare);
        },
        .Arena => |b| {
            const sids = cg.pool.getIdSlice(b.body);
            let i: usize = 0;
            while (i < sids.len) : (i += 1) walkCaptureUsageStmt(cg, sids[i], name, has_deref, has_bare);
        },
        .LabeledBlock => |lbid| {
            const sids = cg.pool.getIdSlice(cg.pool.getLabeledBlock(lbid).block.body);
            let i: usize = 0;
            while (i < sids.len) : (i += 1) walkCaptureUsageStmt(cg, sids[i], name, has_deref, has_bare);
        },
        .Break => |sb| walkCaptureUsageExpr(cg, sb.value, name, has_deref, has_bare),
        .Return => |sr| walkCaptureUsageExpr(cg, sr.value, name, has_deref, has_bare),
        .LabeledBreak => |lbid| walkCaptureUsageExpr(cg, cg.pool.getLabeledBreak(lbid).value, name, has_deref, has_bare),
        .Match => |mid| {
            const m = cg.pool.getMatchExpr(mid);
            walkCaptureUsageExpr(cg, m.disc, name, has_deref, has_bare);
            const aids = cg.pool.getIdSlice(m.arms);
            let i: usize = 0;
            while (i < aids.len) : (i += 1) {
                const arm = cg.pool.getMatchArm(aids[i]);
                walkCaptureUsageExpr(cg, arm.guard, name, has_deref, has_bare);
                walkCaptureUsageStmt(cg, arm.body, name, has_deref, has_bare);
            }
        },
        .Catch => |cid| {
            const c = cg.pool.getCatchExpr(cid);
            walkCaptureUsageExpr(cg, c.expr, name, has_deref, has_bare);
            walkCaptureUsageStmt(cg, c.body, name, has_deref, has_bare);
        },
        .Zig => |z| {
            if (codeContainsWord(cg.astStrText(z.code), name)) has_bare.* = true;
        },
        else => {},
    }
}

fn walkCaptureUsageStmt(cg: *Codegen, sid: StmtId, name: []const u8, has_deref: *bool, has_bare: *bool) {
    if (sid == NO_NODE) return;
    switch (cg.pool.getStmt(sid)) {
        .Expr => |e| walkCaptureUsageExpr(cg, e, name, has_deref, has_bare),
        .Return => |r| walkCaptureUsageExpr(cg, r.arg, name, has_deref, has_bare),
        .Block => |b| {
            const sids = cg.pool.getIdSlice(b.body);
            let i: usize = 0;
            while (i < sids.len) : (i += 1) walkCaptureUsageStmt(cg, sids[i], name, has_deref, has_bare);
        },
        .UnsafeBlock => |b| {
            const sids = cg.pool.getIdSlice(b.body);
            let i: usize = 0;
            while (i < sids.len) : (i += 1) walkCaptureUsageStmt(cg, sids[i], name, has_deref, has_bare);
        },
        .ComptimeBlock => |b| {
            const sids = cg.pool.getIdSlice(b.body);
            let i: usize = 0;
            while (i < sids.len) : (i += 1) walkCaptureUsageStmt(cg, sids[i], name, has_deref, has_bare);
        },
        .ArenaBlock => |b| {
            const sids = cg.pool.getIdSlice(b.body);
            let i: usize = 0;
            while (i < sids.len) : (i += 1) walkCaptureUsageStmt(cg, sids[i], name, has_deref, has_bare);
        },
        .Var => |vid| walkCaptureUsageExpr(cg, cg.pool.getVarDecl(vid).init_expr, name, has_deref, has_bare),
        .If => |if_id| {
            const ifs = cg.pool.getIfStmt(if_id);
            walkCaptureUsageExpr(cg, ifs.cond, name, has_deref, has_bare);
            walkCaptureUsageStmt(cg, ifs.cons, name, has_deref, has_bare);
            walkCaptureUsageStmt(cg, ifs.alt, name, has_deref, has_bare);
        },
        else => {},
    }
}

pub fn shouldAutoPtrCaptureSelfVariant(
    cg: *Codegen,
    variant_name: []const u8,
    cap_name: []const u8,
    arm_body: StmtId,
): bool {
    const payload_ty = lookupSelfVariantPayloadTy(cg, variant_name);
    if (payload_ty == NO_NODE || !isValueContainerPayload(cg, payload_ty)) return false;
    let has_deref = false;
    let has_bare = false;
    walkCaptureUsageStmt(cg, arm_body, cap_name, &has_deref, &has_bare);
    return has_deref && !has_bare;
}
