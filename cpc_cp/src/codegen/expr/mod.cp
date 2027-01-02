// cpc_cp/src/codegen/expr/mod.cp
// 1:1 lossless port of `cpc/src/codegen/expr/mod.rs`.
// Primary expression emission dispatcher (`emitExpr`, `emitExprToOwned`) plus
// shared expression helpers (`maybeBoxJsval`, `maybeWrapTryCall`,
// `lowerTemplateStream`, `escapeZigStringCompat`, `escapeZigFmtString`,
// `emitLvalueExpr`, `emitRvalueExpr`, `wrapRaiiMoveExpr`, `wrapReceiverIfNeeded`).

import std from "std";
import { OwnedBytes, ManagedVec, RaiiColError } from "cap:col";
import { Span, NO_NODE } from "../../span.cp";
import {
    TypeId, ExprId, StmtId, Stmt, Lit, BinaryOp,
} from "../../ast.cp";
import {
    appendEscapedZigIdent, lowerStructBody,
} from "../zig_escape.cp";
import { emitZigOrStruct } from "../decl_class.cp";
import { Codegen, CgStr } from "../state.cp";
import {
    mapErrorType, verifyErrorTypeCompatibility, mapTypeToOwned,
    resolveVarTypeName,
} from "../types_map.cp";
import { inferCpType } from "../types_infer.cp";
import { emitStmt } from "../stmt.cp";
import { checkBorrowOnExpr } from "../borrow.cp";
import { emitExprOps } from "./ops.cp";
import { emitExprCall } from "./call.cp";
import { emitExprErrorFlow } from "./error_flow.cp";
import { emitExprControl } from "./control.cp";
import { emitExprBuiltin } from "./builtin.cp";

fn isAsciiHex(b: u8): bool {
    return (b >= '0' && b <= '9') || (b >= 'a' && b <= 'f') || (b >= 'A' && b <= 'F');
}

/// 1:1 port of `Codegen::escape_zig_string` (handles `\uXXXX` -> `\u{XXXX}` and raw escapes).
pub fn escapeZigStringCompat(s: []const u8, out: *OwnedBytes): RaiiColError!void {
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c == '\\' && i + 1 < s.len && s[i + 1] == '\\') {
            out.appendSlice("\\\\")?;
            i += 2;
        } else if (c == '\\' && i + 1 < s.len && s[i + 1] == '"') {
            out.appendSlice("\\\"")?;
            i += 2;
        } else if (c == '\\'
            && i + 5 < s.len
            && s[i + 1] == 'u'
            && s[i + 2] != '{'
            && isAsciiHex(s[i + 2])
            && isAsciiHex(s[i + 3])
            && isAsciiHex(s[i + 4])
            && isAsciiHex(s[i + 5]))
        {
            out.appendSlice("\\u{")?;
            out.appendSlice(s[i + 2 .. i + 6])?;
            out.appendByte('}')?;
            i += 6;
        } else if (c == '\\' && i + 1 < s.len) {
            const nxt = s[i + 1];
            const valid_esc = (nxt == 'n' || nxt == 'r' || nxt == 't' || nxt == '\\' || nxt == '\'' || nxt == '"')
                || (nxt == 'x' && i + 3 < s.len && isAsciiHex(s[i + 2]) && isAsciiHex(s[i + 3]))
                || (nxt == 'u' && i + 2 < s.len && s[i + 2] == '{');
            if (!valid_esc) {
                out.appendSlice("\\\\")?;
                out.appendByte(nxt)?;
                i += 2;
            } else {
                out.appendByte(c)?;
                i += 1;
            }
        } else if (c == '"') {
            out.appendSlice("\\\"")?;
            i += 1;
        } else if (c == '\n') {
            out.appendSlice("\\n")?;
            i += 1;
        } else if (c == '\r') {
            out.appendSlice("\\r")?;
            i += 1;
        } else if (c == '\t') {
            out.appendSlice("\\t")?;
            i += 1;
        } else {
            out.appendByte(c)?;
            i += 1;
        }
    }
}

/// 1:1 port of `Codegen::escape_zig_fmt_string` (escapes `{`/`}` plus Zig string escapes).
pub fn escapeZigFmtString(s: []const u8, out: *OwnedBytes): RaiiColError!void {
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c == '{') {
            out.appendSlice("{{")?;
            i += 1;
        } else if (c == '}') {
            out.appendSlice("}}")?;
            i += 1;
        } else if (c == '\\' && i + 1 < s.len && s[i + 1] == '\\') {
            out.appendSlice("\\\\")?;
            i += 2;
        } else if (c == '\\' && i + 1 < s.len && s[i + 1] == '"') {
            out.appendSlice("\\\"")?;
            i += 2;
        } else if (c == '\\'
            && i + 5 < s.len
            && s[i + 1] == 'u'
            && s[i + 2] != '{'
            && isAsciiHex(s[i + 2])
            && isAsciiHex(s[i + 3])
            && isAsciiHex(s[i + 4])
            && isAsciiHex(s[i + 5]))
        {
            out.appendSlice("\\u{")?;
            out.appendSlice(s[i + 2 .. i + 6])?;
            out.appendByte('}')?;
            i += 6;
        } else if (c == '\n') {
            out.appendSlice("\\n")?;
            i += 1;
        } else if (c == '\r') {
            out.appendSlice("\\r")?;
            i += 1;
        } else if (c == '\t') {
            out.appendSlice("\\t")?;
            i += 1;
        } else if (c == '\\' && i + 1 < s.len) {
            const nxt = s[i + 1];
            const valid_esc = (nxt == 'n' || nxt == 'r' || nxt == 't' || nxt == '\\' || nxt == '\'' || nxt == '"')
                || (nxt == 'x' && i + 3 < s.len && isAsciiHex(s[i + 2]) && isAsciiHex(s[i + 3]))
                || (nxt == 'u' && i + 2 < s.len && s[i + 2] == '{');
            if (!valid_esc) {
                out.appendSlice("\\\\")?;
                out.appendByte(nxt)?;
                i += 2;
            } else {
                out.appendByte(c)?;
                i += 1;
            }
        } else if (c == '"') {
            out.appendSlice("\\\"")?;
            i += 1;
        } else {
            out.appendByte(c)?;
            i += 1;
        }
    }
}

/// Plan-B JsVal explicit-target boxing.
pub fn maybeBoxJsval(
    cg: *Codegen,
    expr_id: ExprId,
    expr_code: []const u8,
    target_ty: TypeId,
    out: *OwnedBytes,
): RaiiColError!void {
    let is_target_jsval = false;
    if (target_ty != NO_NODE) {
        switch (cg.pool.getType(target_ty)) {
            .Ref => |id| { is_target_jsval = std.mem.eql(u8, cg.astIdentText(id), "JsVal"); },
            .BorrowType => |bt| {
                if (bt.inner != NO_NODE) {
                    switch (cg.pool.getType(bt.inner)) {
                        .Ref => |id| { is_target_jsval = std.mem.eql(u8, cg.astIdentText(id), "JsVal"); },
                        else => {},
                    }
                }
            },
            else => {},
        }
    }
    if (!is_target_jsval) {
        out.appendSlice(expr_code)?;
        return;
    }

    let src_ty = inferCpType(cg, expr_id)?;
    while (src_ty != NO_NODE) {
        switch (cg.pool.getType(src_ty)) {
            .BorrowType => |bt| { src_ty = bt.inner; },
            else => break,
        }
    }
    if (src_ty != NO_NODE) {
        switch (cg.pool.getType(src_ty)) {
            .Ref => |id| {
                if (std.mem.eql(u8, cg.astIdentText(id), "JsVal")) {
                    out.appendSlice(expr_code)?;
                    return;
                }
            },
            else => {},
        }
    }

    if (expr_id != NO_NODE) {
        switch (cg.pool.getExpr(expr_id)) {
            .Lit => |l| {
                switch (l) {
                    .Null => { out.appendSlice("JsVal.nullVal()")?; return; },
                    .Bool => { out.appendFmt("JsVal.boolean({s})", .{expr_code})?; return; },
                    .Int => { out.appendFmt("JsVal.int({s})", .{expr_code})?; return; },
                    .Float => { out.appendFmt("JsVal.num({s})", .{expr_code})?; return; },
                    .Str => { out.appendFmt("JsVal.str({s})", .{expr_code})?; return; },
                    .Undefined => { out.appendSlice("JsVal.undef()")?; return; },
                }
            },
            .Ident => |id| {
                const sym = cg.astIdentText(id);
                if (std.mem.eql(u8, sym, "null")) { out.appendSlice("JsVal.nullVal()")?; return; }
                if (std.mem.eql(u8, sym, "undefined")) { out.appendSlice("JsVal.undef()")?; return; }
            },
            .Neg => |inner| {
                if (inner != NO_NODE) {
                    switch (cg.pool.getExpr(inner)) {
                        .Lit => |l| {
                            switch (l) {
                                .Int => { out.appendFmt("JsVal.int({s})", .{expr_code})?; return; },
                                .Float => { out.appendFmt("JsVal.num({s})", .{expr_code})?; return; },
                                else => {},
                            }
                        },
                        else => {},
                    }
                }
            },
            else => {},
        }
    }

    if (src_ty != NO_NODE) {
        switch (cg.pool.getType(src_ty)) {
            .Bool => { out.appendFmt("JsVal.boolean({s})", .{expr_code})?; return; },
            .F32, .F64 => { out.appendFmt("JsVal.num(@as(f64, {s}))", .{expr_code})?; return; },
            .I8, .U8, .I16, .U16, .I32, .U32, .I64, .U64, .ISize, .USize => {
                out.appendFmt("JsVal.int(@as(i64, @intCast({s})))", .{expr_code})?;
                return;
            },
            .String => { out.appendFmt("JsVal.str({s})", .{expr_code})?; return; },
            .Array => |el| {
                if (el != NO_NODE && switch (cg.pool.getType(el)) { .U8 => true, else => false }) {
                    out.appendFmt("JsVal.str({s})", .{expr_code})?;
                    return;
                }
            },
            else => {},
        }
    }
    out.appendSlice(expr_code)?;
}

pub fn maybeWrapTryCall(
    cg: *Codegen,
    call_code: []const u8,
    raw_ret_ty: TypeId,
    out: *OwnedBytes,
): RaiiColError!void {
    if (!cg.in_try_region || raw_ret_ty == NO_NODE) {
        out.appendSlice(call_code)?;
        return;
    }
    switch (cg.pool.getType(raw_ret_ty)) {
        .ResultType => |rt| {
            const id = cg.nextLambda();
            if (cg.has_try_catch_target) {
                const tgt = cg.try_catch_target;
                * = verifyErrorTypeCompatibility(cg, rt.err_ty, tgt.err_ty)?;
                let tgt_zig = OwnedBytes.init(cg.alloc);
                mapErrorType(cg, tgt.err_ty, &tgt_zig)?;
                out.appendFmt(
                    "(blk_try_{d}: {{ const __r_{d} = {s}; switch (__r_{d}) {{ .err => |__e_{d}| {{ {s} = cp_convert_err({s}, __e_{d}); {s} = true; break :{s}; }}, .ok => |__v_{d}| break :blk_try_{d} __v_{d} }} }})",
                    .{
                        id, id, call_code, id, id, cg.strSlice(tgt.err_var),
                        tgt_zig.asSlice(), id, cg.strSlice(tgt.ok_var),
                        cg.strSlice(tgt.blk_label), id, id, id,
                    },
                )?;
                return;
            }
            if (cg.current_fn_ret_ty != NO_NODE) {
                switch (cg.pool.getType(cg.current_fn_ret_ty)) {
                    .ResultType => |frt| {
                        * = verifyErrorTypeCompatibility(cg, rt.err_ty, frt.err_ty)?;
                        let tgt_zig = OwnedBytes.init(cg.alloc);
                        mapErrorType(cg, frt.err_ty, &tgt_zig)?;
                        out.appendFmt(
                            "(blk_try_{d}: {{ const __r_{d} = {s}; switch (__r_{d}) {{ .err => |__e_{d}| return .{{ .err = cp_convert_err({s}, __e_{d}) }}, .ok => |__v_{d}| break :blk_try_{d} __v_{d} }} }})",
                            .{ id, id, call_code, id, id, tgt_zig.asSlice(), id, id, id, id },
                        )?;
                        return;
                    },
                    else => {},
                }
            }
            cg.reportErrorAt(Span.empty(), "Cannot auto-bubble error in 'try' block inside a function without '!Error' return type or 'catch' handler")?;
        },
        else => {},
    }
    out.appendSlice(call_code)?;
}

pub fn lowerTemplateStream(
    cg: *Codegen,
    tid: u32,
    pat_out: *OwnedBytes,
    args_out: *OwnedBytes,
): RaiiColError!void {
    const t = cg.pool.getTemplate(tid);
    const qids = cg.pool.getIdSlice(t.quasis);
    const eids = cg.pool.getIdSlice(t.expressions);
    if (eids.len == 0) {
        if (qids.len > 0) {
            escapeZigFmtString(cg.astStrText(cg.pool.getStr(qids[0])), pat_out)?;
        }
        return;
    }

    let all_lits = true;
    let ei: usize = 0;
    while (ei < eids.len) : (ei += 1) {
        if (eids[ei] == NO_NODE) {
            all_lits = false;
            break;
        }
        switch (cg.pool.getExpr(eids[ei])) {
            .Lit => {},
            else => {
                all_lits = false;
                break;
            },
        }
    }
    if (all_lits) {
        let folded = OwnedBytes.init(cg.alloc);
        let idx: usize = 0;
        while (idx < qids.len) : (idx += 1) {
            folded.appendSlice(cg.astStrText(cg.pool.getStr(qids[idx])))?;
            if (idx < eids.len) {
                appendLitFolded(cg, eids[idx], &folded)?;
            }
        }
        escapeZigFmtString(folded.asSlice(), pat_out)?;
        return;
    }

    let idx: usize = 0;
    while (idx < qids.len) : (idx += 1) {
        escapeZigFmtString(cg.astStrText(cg.pool.getStr(qids[idx])), pat_out)?;
        if (idx < eids.len) {
            pat_out.appendSlice("{s}")?;
            let ec = emitExprToOwned(cg, eids[idx])?;
            if (!args_out.isEmpty()) args_out.appendSlice(", ")?;
            args_out.appendFmt("cp_fmt({s})", .{ec.asSlice()})?;
        }
    }
}

fn appendLitFolded(cg: *Codegen, eid: ExprId, out: *OwnedBytes): RaiiColError!void {
    switch (cg.pool.getExpr(eid)) {
        .Lit => |lit| {
            switch (lit) {
                .Int => |n| out.appendFmt("{d}", .{n})?,
                .Float => |fv| out.appendFmt("{d}", .{fv})?,
                .Str => |sr| out.appendSlice(cg.astStrText(sr))?,
                .Bool => |bv| out.appendSlice(if (bv) "true" else "false")?,
                .Null => out.appendSlice("null")?,
                .Undefined => out.appendSlice("undefined")?,
            }
        },
        else => {},
    }
}

pub fn emitLvalueExpr(cg: *Codegen, expr_id: ExprId): RaiiColError!OwnedBytes {
    const prev = cg.in_lvalue;
    cg.in_lvalue = true;
    let res = emitExprToOwned(cg, expr_id)?;
    cg.in_lvalue = prev;
    return res;
}

pub fn emitRvalueExpr(cg: *Codegen, expr_id: ExprId): RaiiColError!OwnedBytes {
    const prev = cg.in_lvalue;
    cg.in_lvalue = false;
    let res = emitExprToOwned(cg, expr_id)?;
    cg.in_lvalue = prev;
    return res;
}

pub fn isContainerSinkMethod(name: []const u8): bool {
    return std.mem.eql(u8, name, "push")
        || std.mem.eql(u8, name, "append")
        || std.mem.eql(u8, name, "appendAssumeCapacity")
        || std.mem.eql(u8, name, "insert")
        || std.mem.eql(u8, name, "put")
        || std.mem.eql(u8, name, "pushBack")
        || std.mem.eql(u8, name, "pushFront")
        || std.mem.eql(u8, name, "enqueue")
        || std.mem.eql(u8, name, "add");
}

pub fn extractRaiiMoveSource(cg: *Codegen, expr_id: ExprId): ([]const u8)? {
    let cur = expr_id;
    let guard: usize = 0;
    while (cur != NO_NODE && guard < 16) : (guard += 1) {
        switch (cg.pool.getExpr(cur)) {
            .Ident => |id| return cg.astIdentText(id),
            .Unwrap => |inner| { cur = inner; },
            .Move => |inner| { cur = inner; },
            .NullCoalesce => |nc| { cur = nc.left; },
            else => return null,
        }
    }
    return null;
}

pub fn wrapRaiiMoveExpr(
    cg: *Codegen,
    expr_id: ExprId,
    val_code: []const u8,
    out: *OwnedBytes,
): RaiiColError!void {
    if (!cg.is_state_machine) {
        if (src_sym := extractRaiiMoveSource(cg, expr_id)) {
            const is_borrow = cg.mut_borrow_loop_vars.contains(src_sym)
                || (cg.current_fn_params.contains(src_sym) && !cg.move_fn_params.contains(src_sym));
            if (!is_borrow) {
                if (owner := cg.resolveDropFlagVar(src_sym)) {
                    const lbl_id = cg.nextTmp();
                    out.appendFmt(
                        "(blk_mv_{d}: {{ __{s}_moved = true; break :blk_mv_{d} {s}; }})",
                        .{ lbl_id, owner, lbl_id, val_code },
                    )?;
                    return;
                }
            }
        }
    }
    out.appendSlice(val_code)?;
}

pub fn wrapReceiverIfNeeded(
    cg: *Codegen,
    expr_id: ExprId,
    raw: []const u8,
    out: *OwnedBytes,
): RaiiColError!void {
    let needs_parens = raw.len > 0 && raw[raw.len - 1] == '}' && raw[0] != '(';
    if (!needs_parens && expr_id != NO_NODE) {
        switch (cg.pool.getExpr(expr_id)) {
            .Question, .Catch, .QuestionFallback, .NullCoalesce,
            .Await, .Bin, .Neg, .BitNot => { needs_parens = true; },
            else => {},
        }
    }
    if (needs_parens) {
        out.appendFmt("({s})", .{raw})?;
    } else {
        out.appendSlice(raw)?;
    }
}

// ============================================================================
// Primary Exported Expression Emission Entry Points (EXACT Contract Signatures)
// ============================================================================

pub fn emitExprToOwned(cg: *Codegen, expr_id: ExprId): RaiiColError!OwnedBytes {
    let out = OwnedBytes.init(cg.alloc);
    emitExpr(cg, expr_id, &out)?;
    return out;
}

pub fn emitExpr(cg: *Codegen, expr_id: ExprId, out: *OwnedBytes): RaiiColError!void {
    if (expr_id == NO_NODE) {
        out.appendByte('0')?;
        return;
    }
    const is_lvalue_expr = switch (cg.pool.getExpr(expr_id)) {
        .Ident, .Member, .Index, .Deref, .Unwrap, .Slice, .Borrow => true,
        else => false,
    };
    if (cg.in_lvalue && !is_lvalue_expr) {
        let rv = emitRvalueExpr(cg, expr_id)?;
        out.appendSlice(rv.asSlice())?;
        return;
    }
    emitExprInner(cg, expr_id, out)?;
}

struct ObjPropEntry {
    key: CgStr = CgStr.empty(),
    val: CgStr = CgStr.empty(),
}

fn upsertObjProp(
    cg: *Codegen,
    props: *ManagedVec<ObjPropEntry>,
    k: []const u8,
    v: []const u8,
): RaiiColError!void {
    let i: usize = 0;
    while (i < props.len) : (i += 1) {
        if (std.mem.eql(u8, cg.strSlice(props.items[i].key), k)) {
            props.items[i].val = cg.internStr(v)?;
            return;
        }
    }
    props.push(ObjPropEntry{
        key: cg.internStr(k)?,
        val: cg.internStr(v)?,
    })?;
}

fn emitExprInner(cg: *Codegen, expr_id: ExprId, out: *OwnedBytes): RaiiColError!void {
    switch (cg.pool.getExpr(expr_id)) {
        .Lit => |lit| {
            switch (lit) {
                .Int => |v| out.appendFmt("{d}", .{v})?,
                .Float => |f| {
                    if (std.math.isNan(f)) {
                        out.appendSlice("std.math.nan(f64)")?;
                    } else if (std.math.isInf(f)) {
                        if (std.math.signbit(f)) {
                            out.appendSlice("-std.math.inf(f64)")?;
                        } else {
                            out.appendSlice("std.math.inf(f64)")?;
                        }
                    } else {
                        let tmp = OwnedBytes.init(cg.alloc);
                        tmp.appendFmt("{d}", .{f})?;
                        const ts = tmp.asSlice();
                        if (std.mem.indexOfScalar(u8, ts, '.') != null
                            || std.mem.indexOfScalar(u8, ts, 'e') != null
                            || std.mem.indexOfScalar(u8, ts, 'E') != null)
                        {
                            out.appendSlice(ts)?;
                        } else {
                            out.appendFmt("{s}.0", .{ts})?;
                        }
                    }
                },
                .Str => |sr| {
                    out.appendByte('"')?;
                    escapeZigStringCompat(cg.astStrText(sr), out)?;
                    out.appendByte('"')?;
                },
                .Bool => |b| out.appendSlice(if (b) "true" else "false")?,
                .Null => out.appendSlice("null")?,
                .Undefined => out.appendSlice("undefined")?,
            }
        },
        .Ident, .Borrow, .Move, .Bin, .Cast, .BitNot, .Neg, .Deref, .Unwrap => {
            emitExprOps(cg, expr_id, out)?;
        },
        .Call => emitExprCall(cg, expr_id, out)?,
        .Question, .QuestionFallback, .NullCoalesce, .Catch,
        .ErrWrap, .BoxNew, .Downcast, .EnumInit => {
            emitExprErrorFlow(cg, expr_id, out)?;
        },
        .OptMember, .OptCall, .Match, .If, .New, .Await, .Member,
        .Arrow, .Unsafe, .ComptimeExpr, .Comptime, .Arena => {
            emitExprControl(cg, expr_id, out)?;
        },
        .Builtin => emitExprBuiltin(cg, expr_id, out)?,
        .Object => |fields| {
            const fids = cg.pool.getIdSlice(fields);
            let all_positional = fids.len > 0;
            let fi: usize = 0;
            while (fi < fids.len) : (fi += 1) {
                const f = cg.pool.getObjectField(fids[fi]);
                if (f.key != null || f.is_spread) {
                    all_positional = false;
                    break;
                }
            }
            if (all_positional) {
                out.appendSlice(".{ ")?;
                let i: usize = 0;
                while (i < fids.len) : (i += 1) {
                    if (i > 0) out.appendSlice(", ")?;
                    const f = cg.pool.getObjectField(fids[i]);
                    let fv = emitExprToOwned(cg, f.val)?;
                    wrapRaiiMoveExpr(cg, f.val, fv.asSlice(), out)?;
                }
                out.appendSlice(" }")?;
                return;
            }
            let props = ManagedVec<ObjPropEntry>.init(cg.alloc);
            let i: usize = 0;
            while (i < fids.len) : (i += 1) {
                const f = cg.pool.getObjectField(fids[i]);
                if (f.is_spread) {
                    let base_code = emitExprToOwned(cg, f.val)?;
                    const base_ty = inferCpType(cg, f.val)?;
                    if (base_ty != NO_NODE) {
                        switch (cg.pool.getType(base_ty)) {
                            .Object => |sub_fs| {
                                const sfids = cg.pool.getIdSlice(sub_fs);
                                let si: usize = 0;
                                while (si < sfids.len) : (si += 1) {
                                    const k = cg.astIdentText(cg.pool.getField(sfids[si]).ident);
                                    let vc = OwnedBytes.init(cg.alloc);
                                    vc.appendFmt("{s}.{s}", .{ base_code.asSlice(), k })?;
                                    upsertObjProp(cg, &props, k, vc.asSlice())?;
                                }
                            },
                            .Ref => |cid| {
                                if (cls_id := cg.class_defs.get(cg.astIdentText(cid))) {
                                    const cfids = cg.pool.getIdSlice(cg.pool.getClass(cls_id).fields);
                                    let ci: usize = 0;
                                    while (ci < cfids.len) : (ci += 1) {
                                        const k = cg.astIdentText(cg.pool.getField(cfids[ci]).ident);
                                        let vc = OwnedBytes.init(cg.alloc);
                                        vc.appendFmt("{s}.{s}", .{ base_code.asSlice(), k })?;
                                        upsertObjProp(cg, &props, k, vc.asSlice())?;
                                    }
                                }
                            },
                            else => {},
                        }
                    }
                } else if (key := f.key) {
                    let raw_val = emitExprToOwned(cg, f.val)?;
                    let val_code = OwnedBytes.init(cg.alloc);
                    wrapRaiiMoveExpr(cg, f.val, raw_val.asSlice(), &val_code)?;
                    upsertObjProp(cg, &props, cg.astIdentText(key), val_code.asSlice())?;
                }
            }
            if (props.len == 0) {
                out.appendSlice(".{}")?;
                return;
            }
            out.appendSlice(".{ ")?;
            let pi: usize = 0;
            while (pi < props.len) : (pi += 1) {
                if (pi > 0) out.appendSlice(", ")?;
                const k = cg.strSlice(props.items[pi].key);
                const v = cg.strSlice(props.items[pi].val);
                out.appendByte('.')?;
                appendEscapedZigIdent(out, k)?;
                out.appendSlice(" = ")?;
                if (std.mem.eql(u8, v, ".{}")
                    && (std.mem.eql(u8, k, "null") || std.mem.eql(u8, k, "none") || std.mem.eql(u8, k, "void")))
                {
                    out.appendSlice("{}")?;
                } else {
                    out.appendSlice(v)?;
                }
            }
            out.appendSlice(" }")?;
        },
        .Dict => |fields| {
            let sets = OwnedBytes.init(cg.alloc);
            const fids = cg.pool.getIdSlice(fields);
            let i: usize = 0;
            while (i < fids.len) : (i += 1) {
                const f = cg.pool.getObjectField(fids[i]);
                if (f.is_spread) {
                    let bc = emitExprToOwned(cg, f.val)?;
                    sets.appendFmt("_dict.put_all({s}); ", .{bc.asSlice()})?;
                } else if (key := f.key) {
                    let vc = emitExprToOwned(cg, f.val)?;
                    sets.appendFmt("_ = _dict.set(\"{s}\", {s}); ", .{ cg.astIdentText(key), vc.asSlice() })?;
                }
            }
            out.appendFmt(
                "(blk: {{ const _dict = Dict._create({s}) catch unreachable; {s}break :blk _dict; }})",
                .{ cg.currentAllocator(), sets.asSlice() },
            )?;
        },
        .Index => |idx| {
            checkBorrowOnExpr(cg, expr_id)?;
            let obj_code = emitExprToOwned(cg, idx.obj)?;
            let idx_code = emitRvalueExpr(cg, idx.index)?;
            let obj_ty = inferCpType(cg, idx.obj)?;
            while (obj_ty != NO_NODE) {
                switch (cg.pool.getType(obj_ty)) {
                    .BorrowType => |bt| { obj_ty = bt.inner; },
                    else => break,
                }
            }
            const is_jsval = obj_ty != NO_NODE && switch (cg.pool.getType(obj_ty)) {
                .Ref => |id| std.mem.eql(u8, cg.astIdentText(id), "JsVal"),
                else => false,
            };
            if (is_jsval) {
                let idx_ty = inferCpType(cg, idx.index)?;
                while (idx_ty != NO_NODE) {
                    switch (cg.pool.getType(idx_ty)) {
                        .BorrowType => |bt| { idx_ty = bt.inner; },
                        else => break,
                    }
                }
                const idx_is_jsval = idx_ty != NO_NODE && switch (cg.pool.getType(idx_ty)) {
                    .Ref => |id| std.mem.eql(u8, cg.astIdentText(id), "JsVal"),
                    else => false,
                };
                if (idx_is_jsval) {
                    out.appendFmt("({s}).getVal({s})", .{ obj_code.asSlice(), idx_code.asSlice() })?;
                    return;
                }
                const is_str_idx = (idx.index != NO_NODE && switch (cg.pool.getExpr(idx.index)) {
                    .Lit => |l| switch (l) { .Str => true, else => false },
                    else => false,
                }) || (idx_ty != NO_NODE && switch (cg.pool.getType(idx_ty)) { .String, .Array => true, else => false });
                const is_int_lit = idx.index != NO_NODE && switch (cg.pool.getExpr(idx.index)) {
                    .Lit => |l| switch (l) { .Int => true, else => false },
                    else => false,
                };
                if (is_str_idx) {
                    out.appendFmt("({s}).get({s})", .{ obj_code.asSlice(), idx_code.asSlice() })?;
                } else if (is_int_lit || std.mem.startsWith(u8, idx_code.asSlice(), "@as(usize,")) {
                    out.appendFmt("({s}).at({s})", .{ obj_code.asSlice(), idx_code.asSlice() })?;
                } else if (std.mem.startsWith(u8, idx_code.asSlice(), "@intCast(")) {
                    out.appendFmt("({s}).at(@as(usize, {s}))", .{ obj_code.asSlice(), idx_code.asSlice() })?;
                } else {
                    out.appendFmt("({s}).at(@as(usize, @intCast({s})))", .{ obj_code.asSlice(), idx_code.asSlice() })?;
                }
                return;
            }
            let is_collection = false;
            if (obj_ty != NO_NODE) {
                switch (cg.pool.getType(obj_ty)) {
                    .Dict, .Map => { is_collection = true; },
                    .Ref => |id| {
                        const sym = cg.astIdentText(id);
                        is_collection = std.mem.eql(u8, sym, "Dict") || std.mem.eql(u8, sym, "Map") || std.mem.eql(u8, sym, "VecDeque");
                    },
                    else => {},
                }
            }
            if (!is_collection) {
                let safe_obj = OwnedBytes.init(cg.alloc);
                wrapReceiverIfNeeded(cg, idx.obj, obj_code.asSlice(), &safe_obj)?;
                const is_int_lit = idx.index != NO_NODE && switch (cg.pool.getExpr(idx.index)) {
                    .Lit => |l| switch (l) { .Int => true, else => false },
                    else => false,
                };
                if (is_int_lit || std.mem.startsWith(u8, idx_code.asSlice(), "@as(usize,")) {
                    out.appendFmt("{s}[{s}]", .{ safe_obj.asSlice(), idx_code.asSlice() })?;
                } else if (std.mem.startsWith(u8, idx_code.asSlice(), "@intCast(")) {
                    out.appendFmt("{s}[@as(usize, {s})]", .{ safe_obj.asSlice(), idx_code.asSlice() })?;
                } else {
                    out.appendFmt("{s}[@as(usize, @intCast({s}))]", .{ safe_obj.asSlice(), idx_code.asSlice() })?;
                }
            } else {
                out.appendFmt("cp_index_get({s}, {s})", .{ obj_code.asSlice(), idx_code.asSlice() })?;
            }
        },
        .Array => |items| {
            const iids = cg.pool.getIdSlice(items);
            if (iids.len == 0) {
                out.appendSlice(if (cg.expected_fixed_array) ".{}" else "&.{}")?;
                return;
            }
            let arr_buf = OwnedBytes.init(cg.alloc);
            let first_elem = OwnedBytes.init(cg.alloc);
            arr_buf.appendSlice(".{ ")?;
            let i: usize = 0;
            while (i < iids.len) : (i += 1) {
                if (i > 0) arr_buf.appendSlice(", ")?;
                let raw = emitExprToOwned(cg, iids[i])?;
                let wrapped = OwnedBytes.init(cg.alloc);
                wrapRaiiMoveExpr(cg, iids[i], raw.asSlice(), &wrapped)?;
                if (i == 0) first_elem.appendSlice(wrapped.asSlice())?;
                arr_buf.appendSlice(wrapped.asSlice())?;
            }
            arr_buf.appendSlice(" }")?;
            if (cg.expected_array_elem_type != NO_NODE || cg.is_comptime || cg.is_lib_mode) {
                out.appendSlice(arr_buf.asSlice())?;
                return;
            }
            let elem_zig = OwnedBytes.init(cg.alloc);
            const first_ty = inferCpType(cg, iids[0])?;
            const valid_ty = first_ty != NO_NODE && switch (cg.pool.getType(first_ty)) { .Any => false, else => true };
            if (valid_ty) {
                let m = mapTypeToOwned(cg, first_ty)?;
                elem_zig.appendSlice(m.asSlice())?;
            } else {
                const is_int = switch (cg.pool.getExpr(iids[0])) {
                    .Lit => |l| switch (l) { .Int => true, else => false },
                    .Neg => |inn| inn != NO_NODE && switch (cg.pool.getExpr(inn)) { .Lit => |l| switch (l) { .Int => true, else => false }, else => false },
                    .BitNot => |inn| inn != NO_NODE && switch (cg.pool.getExpr(inn)) { .Lit => |l| switch (l) { .Int => true, else => false }, else => false },
                    else => false,
                };
                const is_float = switch (cg.pool.getExpr(iids[0])) {
                    .Lit => |l| switch (l) { .Float => true, else => false },
                    .Neg => |inn| inn != NO_NODE && switch (cg.pool.getExpr(inn)) { .Lit => |l| switch (l) { .Float => true, else => false }, else => false },
                    else => false,
                };
                if (is_int) {
                    elem_zig.appendSlice("i32")?;
                } else if (is_float) {
                    elem_zig.appendSlice("f32")?;
                } else {
                    elem_zig.appendFmt("@TypeOf({s})", .{first_elem.asSlice()})?;
                }
            }
            out.appendFmt("cp_array_lit({s}, &{s})", .{ elem_zig.asSlice(), arr_buf.asSlice() })?;
        },
        .ArrayRepeat => |ar| {
            const outer_expected = cg.expected_array_elem_type;
            let inner_expected: TypeId = NO_NODE;
            if (outer_expected != NO_NODE) {
                switch (cg.pool.getType(outer_expected)) {
                    .FixedArray => |fa| { inner_expected = fa.elem; },
                    .Array => |inner| { inner_expected = inner; },
                    else => {},
                }
            }
            cg.expected_array_elem_type = inner_expected;
            let val_code = emitExprToOwned(cg, ar.val)?;
            cg.expected_array_elem_type = NO_NODE;
            let count_code = emitExprToOwned(cg, ar.count)?;
            cg.expected_array_elem_type = outer_expected;

            let elem_ty = if (outer_expected != NO_NODE) outer_expected else inferCpType(cg, ar.val)?;
            let elem_zig = if (elem_ty != NO_NODE) mapTypeToOwned(cg, elem_ty)? else OwnedBytes.fromSlice(cg.alloc, "u8")?;
            out.appendFmt(
                "@as([{s}]{s}, @splat(@as({s}, {s})))",
                .{ count_code.asSlice(), elem_zig.asSlice(), elem_zig.asSlice(), val_code.asSlice() },
            )?;
        },
        .Slice => |s| {
            if (s.obj != NO_NODE) {
                switch (cg.pool.getExpr(s.obj)) {
                    .Ident => |id| { * = cg.uninitialized_vars.remove(cg.astIdentText(id)); },
                    else => {},
                }
            }
            let obj_code = emitExprToOwned(cg, s.obj)?;
            let start_code = if (s.start != NO_NODE) emitRvalueExpr(cg, s.start)? else OwnedBytes.fromSlice(cg.alloc, "0")?;
            let sentinel_code = OwnedBytes.init(cg.alloc);
            if (s.sentinel != NO_NODE) {
                let sc = emitRvalueExpr(cg, s.sentinel)?;
                sentinel_code.appendFmt(" :{s}", .{sc.asSlice()})?;
            }
            if (s.end != NO_NODE) {
                let end_code = emitRvalueExpr(cg, s.end)?;
                out.appendFmt("{s}[{s}..{s}{s}]", .{ obj_code.asSlice(), start_code.asSlice(), end_code.asSlice(), sentinel_code.asSlice() })?;
            } else {
                out.appendFmt("{s}[{s}..{s}]", .{ obj_code.asSlice(), start_code.asSlice(), sentinel_code.asSlice() })?;
            }
        },
        .ReflectType => |rt| {
            if (rt.target_ty != NO_NODE) {
                switch (cg.pool.getType(rt.target_ty)) {
                    .Ref => |id| {
                        out.appendFmt("_get_typeinfo_{s}()", .{cg.astIdentText(id)})?;
                        return;
                    },
                    else => {},
                }
            }
            out.appendSlice("@panic(\"Cannot reflect non-class type\")")?;
        },
        .TypeVal => |tv| {
            let mapped = mapTypeToOwned(cg, tv.target_ty)?;
            out.appendSlice(mapped.asSlice())?;
        },
        .ReflectOf => |ro| {
            let cname_buf = OwnedBytes.init(cg.alloc);
            let is_ident = false;
            if (ro.expr != NO_NODE) {
                switch (cg.pool.getExpr(ro.expr)) {
                    .Ident => |id| {
                        is_ident = true;
                        if (vn := resolveVarTypeName(cg, cg.astIdentText(id))) {
                            cname_buf.appendSlice(vn)?;
                        }
                    },
                    else => {
                        const inf = inferCpType(cg, ro.expr)?;
                        if (inf != NO_NODE) {
                            switch (cg.pool.getType(inf)) {
                                .Ref => |id| { cname_buf.appendSlice(cg.astIdentText(id))?; },
                                else => {},
                            }
                        }
                    },
                }
            }
            if (!cname_buf.isEmpty()) {
                if (is_ident) {
                    out.appendFmt("_get_typeinfo_{s}()", .{cname_buf.asSlice()})?;
                } else {
                    let ec = emitExprToOwned(cg, ro.expr)?;
                    out.appendFmt("(blk: {{ _ = {s}; break :blk _get_typeinfo_{s}(); }})", .{ ec.asSlice(), cname_buf.asSlice() })?;
                }
            } else {
                out.appendSlice("@panic(\"Cannot determine type for reflect.of\")")?;
            }
        },
        .Range => out.appendByte('0')?,
        .Template => |tid| {
            const t = cg.pool.getTemplate(tid);
            const qids = cg.pool.getIdSlice(t.quasis);
            const eids = cg.pool.getIdSlice(t.expressions);
            if (eids.len == 0) {
                out.appendByte('"')?;
                if (qids.len > 0) {
                    escapeZigStringCompat(cg.astStrText(cg.pool.getStr(qids[0])), out)?;
                }
                out.appendByte('"')?;
                return;
            }
            let all_lits = true;
            let ei: usize = 0;
            while (ei < eids.len) : (ei += 1) {
                if (eids[ei] == NO_NODE || switch (cg.pool.getExpr(eids[ei])) { .Lit => false, else => true }) {
                    all_lits = false;
                    break;
                }
            }
            if (all_lits) {
                let folded = OwnedBytes.init(cg.alloc);
                let idx: usize = 0;
                while (idx < qids.len) : (idx += 1) {
                    folded.appendSlice(cg.astStrText(cg.pool.getStr(qids[idx])))?;
                    if (idx < eids.len) appendLitFolded(cg, eids[idx], &folded)?;
                }
                out.appendByte('"')?;
                escapeZigStringCompat(folded.asSlice(), out)?;
                out.appendByte('"')?;
                return;
            }
            let pat = OwnedBytes.init(cg.alloc);
            let args_s = OwnedBytes.init(cg.alloc);
            lowerTemplateStream(cg, tid, &pat, &args_s)?;
            out.appendFmt(
                "(std.fmt.allocPrint({s}, \"{s}\", .{{ {s} }}) catch unreachable)",
                .{ cg.currentAllocator(), pat.asSlice(), args_s.asSlice() },
            )?;
        },
        .Continue => out.appendSlice("continue")?,
        .Break => |sb| {
            if (sb.value != NO_NODE) {
                let vc = emitExprToOwned(cg, sb.value)?;
                if (!cg.current_block_label.isEmpty()) {
                    out.appendFmt("break :{s} {s}", .{ cg.strSlice(cg.current_block_label), vc.asSlice() })?;
                } else {
                    out.appendFmt("break {s}", .{vc.asSlice()})?;
                }
            } else if (!cg.current_block_label.isEmpty()) {
                out.appendFmt("break :{s}", .{cg.strSlice(cg.current_block_label)})?;
            } else {
                out.appendSlice("break")?;
            }
        },
        .LabeledBreak => |lbid| {
            const lb = cg.pool.getLabeledBreak(lbid);
            if (lb.value != NO_NODE) {
                let vc = emitExprToOwned(cg, lb.value)?;
                out.appendFmt("break :{s} {s}", .{ cg.astIdentText(lb.label), vc.asSlice() })?;
            } else {
                out.appendFmt("break :{s}", .{cg.astIdentText(lb.label)})?;
            }
        },
        .LabeledContinue => |lcid| {
            const lc = cg.pool.getLabeledContinue(lcid);
            out.appendFmt("continue :{s}", .{cg.astIdentText(lc.label)})?;
        },
        .While => |we| {
            const case_start = cg.current_case_content.content.len;
            const case_nl = cg.current_case_content.newline_count;
            const old_blk = cg.current_block_label;
            cg.current_block_label = CgStr.empty();
            const w_stmt = cg.pool.pushStmt(Stmt{ While: we.stmt })?;
            emitStmt(cg, w_stmt)?;
            let while_code = OwnedBytes.fromSlice(cg.alloc, std.mem.trim(u8, cg.current_case_content.asSlice()[case_start..], " \t\r\n"))?;
            cg.current_case_content.content.truncate(case_start);
            cg.current_case_content.newline_count = case_nl;
            cg.current_block_label = old_blk;
            if (we.else_expr != NO_NODE) {
                let ec = emitExprToOwned(cg, we.else_expr)?;
                out.appendFmt("({s} else {s})", .{ while_code.asSlice(), ec.asSlice() })?;
            } else {
                out.appendFmt("({s})", .{while_code.asSlice()})?;
            }
        },
        .LabeledBlock => |lbid| {
            const lb = cg.pool.getLabeledBlock(lbid);
            const blk_label_buf = OwnedBytes.fromSlice(cg.alloc, if (l := lb.label) cg.astIdentText(l) else "blk")?;
            const blk_label = blk_label_buf.asSlice();
            const case_start = cg.current_case_content.content.len;
            const case_nl = cg.current_case_content.newline_count;
            const old_blk = cg.current_block_label;
            cg.current_block_label = cg.internStr(blk_label)?;
            const sids = cg.pool.getIdSlice(lb.block.body);
            let idx: usize = 0;
            while (idx < sids.len) : (idx += 1) {
                if (idx + 1 == sids.len) {
                    switch (cg.pool.getStmt(sids[idx])) {
                        .Expr => |e| {
                            let is_stmt_like = false;
                            if (e != NO_NODE) {
                                switch (cg.pool.getExpr(e)) {
                                    .Break, .LabeledBreak, .Return => { is_stmt_like = true; },
                                    .Bin => |b| { is_stmt_like = b.op == BinaryOp.Assign; },
                                    .Builtin => |b| {
                                        const bn = cg.astStrText(b.name);
                                        is_stmt_like = std.mem.eql(u8, bn, "@compileError")
                                            || std.mem.eql(u8, bn, "@panic")
                                            || std.mem.eql(u8, bn, "@trap");
                                    },
                                    else => {},
                                }
                            }
                            if (is_stmt_like) {
                                emitStmt(cg, sids[idx])?;
                            } else {
                                let ec = emitExprToOwned(cg, e)?;
                                let brk = OwnedBytes.init(cg.alloc);
                                brk.appendFmt("break :{s} {s};", .{ blk_label, ec.asSlice() })?;
                                cg.writeToCase(brk.asSlice())?;
                            }
                        },
                        else => emitStmt(cg, sids[idx])?,
                    }
                } else {
                    emitStmt(cg, sids[idx])?;
                }
            }
            cg.current_block_label = old_blk;
            let body_str = OwnedBytes.fromSlice(cg.alloc, cg.current_case_content.asSlice()[case_start..])?;
            cg.current_case_content.content.truncate(case_start);
            cg.current_case_content.newline_count = case_nl;
            let needle = OwnedBytes.init(cg.alloc);
            needle.appendFmt(":{s}", .{blk_label})?;
            const uses_label = std.mem.indexOf(u8, body_str.asSlice(), needle.asSlice()) != null;
            if (lb.label != null || uses_label) {
                out.appendFmt("{s}: {{\n{s}}}", .{ blk_label, body_str.asSlice() })?;
            } else {
                out.appendFmt("({{\n{s}}})", .{body_str.asSlice()})?;
            }
        },
        .Return => |sr| {
            if (sr.value != NO_NODE) {
                let vc = emitExprToOwned(cg, sr.value)?;
                out.appendFmt("return {s}", .{vc.asSlice()})?;
            } else {
                out.appendSlice("return")?;
            }
        },
        .InlineAsm => |ia| {
            const vol: []const u8 = if (ia.is_volatile) " volatile" else "";
            out.appendFmt("asm{s} ({s})", .{ vol, cg.astStrText(ia.content) })?;
        },
        .ComptimeMap => |cm| {
            let val_zig = OwnedBytes.init(cg.alloc);
            const eids = cg.pool.getIdSlice(cm.entries);
            if (cm.target_ty != NO_NODE) {
                let m = mapTypeToOwned(cg, cm.target_ty)?;
                val_zig.appendSlice(m.asSlice())?;
            } else if (eids.len > 0) {
                const first_val = cg.pool.getObjectField(eids[0]).val;
                const inf = inferCpType(cg, first_val)?;
                if (inf != NO_NODE) {
                    let m = mapTypeToOwned(cg, inf)?;
                    val_zig.appendSlice(m.asSlice())?;
                } else if (first_val != NO_NODE) {
                    switch (cg.pool.getExpr(first_val)) {
                        .Member => |mid| {
                            const m = cg.pool.getMemberExpr(mid);
                            if (m.obj != NO_NODE) {
                                switch (cg.pool.getExpr(m.obj)) {
                                    .Ident => |id| val_zig.appendSlice(cg.astIdentText(id))?,
                                    else => val_zig.appendSlice("anytype")?,
                                }
                            } else {
                                val_zig.appendSlice("anytype")?;
                            }
                        },
                        .EnumInit => |eiid| {
                            const en = cg.astIdentText(cg.pool.getEnumInit(eiid).enum_name);
                            val_zig.appendSlice(if (en.len > 0) en else "anytype")?;
                        },
                        else => val_zig.appendSlice("anytype")?,
                    }
                } else {
                    val_zig.appendSlice("anytype")?;
                }
            } else {
                val_zig.appendSlice("anytype")?;
            }
            out.appendFmt("std.StaticStringMap({s}).initComptime(.{{ ", .{val_zig.asSlice()})?;
            let i: usize = 0;
            while (i < eids.len) : (i += 1) {
                if (i > 0) out.appendSlice(", ")?;
                const f = cg.pool.getObjectField(eids[i]);
                let vc = emitExprToOwned(cg, f.val)?;
                const k: []const u8 = if (ki := f.key) cg.astIdentText(ki) else "";
                out.appendFmt(".{{ \"{s}\", {s} }}", .{ k, vc.asSlice() })?;
            }
            out.appendSlice(" })")?;
        },
        .Zig => |z| {
            const raw = cg.astStrText(z.code);
            if (std.mem.eql(u8, std.mem.trim(u8, raw, " \t\r\n"), "*const !")) {
                out.appendSlice("*const anyopaque")?;
            } else {
                emitZigOrStruct(cg, raw, out)?;
            }
        },
        else => out.appendByte('0')?,
    }
}
