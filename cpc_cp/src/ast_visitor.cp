// cpc_cp/src/ast_visitor.cp
// 1:1 lossless port of cpc/src/ast_visitor.rs over the Indexed Arena AST (`AstPool` + `Module`).
// Provides generic indexed AST walking, referenced-identifier extraction, declared-variable
// collection, and a reusable `AstWalkSummary` collector for calls, imports, declarations & refs.

import std from "std";
import { ManagedStringMap, RaiiColError } from "cap:col";
import { NO_NODE } from "./span.cp";
import {
    IdRange,
    Module, ModuleItemId, DeclId, FuncId, ClassId, StmtId, PatternId, TypeId, ExprId,
    BlockStmt, ErrorType, ArraySize, RangeBound, BinaryOp
} from "./ast.cp";
import { AstPool } from "./ast_pool.cp";

// ============================================================================
// ASCII Word Extraction Helpers
// ============================================================================

fn isAsciiAlnumOrUnderscore(b: u8): bool {
    return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || (b >= '0' && b <= '9') || b == '_';
}

fn isAsciiDigit(b: u8): bool {
    return b >= '0' && b <= '9';
}

fn isAllIdentChars(s: []const u8): bool {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (!isAsciiAlnumOrUnderscore(s[i])) return false;
    }
    return true;
}

/// Extracts all identifier-like words (`[A-Za-z_][A-Za-z0-9_]*`) from `s` into `vars`.
pub fn extractWordsFromStr(s: []const u8, vars: *ManagedStringMap<bool>): RaiiColError!void {
    let i: usize = 0;
    while (i < s.len) {
        if (isAsciiAlnumOrUnderscore(s[i])) {
            const start = i;
            i += 1;
            while (i < s.len && isAsciiAlnumOrUnderscore(s[i])) : (i += 1) {}
            if (!isAsciiDigit(s[start])) {
                vars.put(s[start..i], true)?;
            }
        } else {
            i += 1;
        }
    }
}

// ============================================================================
// Referenced Variable Walkers (1:1 parity with cpc/src/ast_visitor.rs)
// ============================================================================

pub fn findReferencedVarsInErrorType(
    pool: &AstPool,
    source: []const u8,
    err_ty: ErrorType,
    vars: *ManagedStringMap<bool>,
): RaiiColError!void {
    switch (err_ty) {
        .Named id => { extractWordsFromStr(pool.identText(source, id), vars)?; },
        .BoxDyn id => { extractWordsFromStr(pool.identText(source, id), vars)?; },
        .Union ids => {
            const slice = pool.getIdSlice(ids);
            let i: usize = 0;
            while (i < slice.len) : (i += 1) {
                const id = pool.getIdent(slice[i]);
                extractWordsFromStr(pool.identText(source, id), vars)?;
            }
        },
        .AnonSet ids => {
            const slice = pool.getIdSlice(ids);
            let i: usize = 0;
            while (i < slice.len) : (i += 1) {
                const id = pool.getIdent(slice[i]);
                extractWordsFromStr(pool.identText(source, id), vars)?;
            }
        },
        .DefaultError => {},
        .AnyErr => {},
    }
}

pub fn findReferencedVarsInType(
    pool: &AstPool,
    source: []const u8,
    ty_id: TypeId,
    vars: *ManagedStringMap<bool>,
): RaiiColError!void {
    if (ty_id == NO_NODE) return;
    const ty = pool.getType(ty_id);
    switch (ty) {
        .Ref id => { extractWordsFromStr(pool.identText(source, id), vars)?; },
        .BoxDyn id => { extractWordsFromStr(pool.identText(source, id), vars)?; },
        .BareDyn id => { extractWordsFromStr(pool.identText(source, id), vars)?; },
        .Array inner => { findReferencedVarsInType(pool, source, inner, vars)?; },
        .Optional inner => { findReferencedVarsInType(pool, source, inner, vars)?; },
        .ErrorUnion inner => { findReferencedVarsInType(pool, source, inner, vars)?; },
        .Set inner => { findReferencedVarsInType(pool, source, inner, vars)?; },
        .Shared inner => { findReferencedVarsInType(pool, source, inner, vars)?; },
        .SentinelPtr sp => { findReferencedVarsInType(pool, source, sp.inner, vars)?; },
        .SentinelSlice ss => { findReferencedVarsInType(pool, source, ss.inner, vars)?; },
        .FixedArray fa => {
            findReferencedVarsInType(pool, source, fa.elem, vars)?;
            switch (fa.size) {
                .Ident id => { extractWordsFromStr(pool.identText(source, id), vars)?; },
                .Expr sref => { extractWordsFromStr(pool.strSlice(source, sref), vars)?; },
                .Literal => {},
            }
        },
        .BorrowType bt => { findReferencedVarsInType(pool, source, bt.inner, vars)?; },
        .RawPtr rp => { findReferencedVarsInType(pool, source, rp.inner, vars)?; },
        .ManyRawPtr inner => { findReferencedVarsInType(pool, source, inner, vars)?; },
        .CPtr inner => { findReferencedVarsInType(pool, source, inner, vars)?; },
        .Aligned al => { findReferencedVarsInType(pool, source, al.inner, vars)?; },
        .ResultType rt => {
            findReferencedVarsInType(pool, source, rt.ok_ty, vars)?;
            findReferencedVarsInErrorType(pool, source, rt.err_ty, vars)?;
        },
        .Map mp => {
            findReferencedVarsInType(pool, source, mp.key, vars)?;
            findReferencedVarsInType(pool, source, mp.val, vars)?;
        },
        .Dict dp => {
            findReferencedVarsInType(pool, source, dp.key, vars)?;
            findReferencedVarsInType(pool, source, dp.val, vars)?;
        },
        .Tuple elems => {
            const ids = pool.getIdSlice(elems);
            let i: usize = 0;
            while (i < ids.len) : (i += 1) {
                findReferencedVarsInType(pool, source, ids[i], vars)?;
            }
        },
        .Object fields => {
            const ids = pool.getIdSlice(fields);
            let i: usize = 0;
            while (i < ids.len) : (i += 1) {
                const f = pool.getField(ids[i]);
                findReferencedVarsInType(pool, source, f.ty, vars)?;
            }
        },
        .Fn ft => {
            const pids = pool.getIdSlice(ft.params);
            let i: usize = 0;
            while (i < pids.len) : (i += 1) {
                findReferencedVarsInType(pool, source, pids[i], vars)?;
            }
            findReferencedVarsInType(pool, source, ft.ret, vars)?;
        },
        .CFn ft => {
            const pids = pool.getIdSlice(ft.params);
            let i: usize = 0;
            while (i < pids.len) : (i += 1) {
                findReferencedVarsInType(pool, source, pids[i], vars)?;
            }
            findReferencedVarsInType(pool, source, ft.ret, vars)?;
        },
        .Conditional ct => {
            findReferencedVarsInExpr(pool, source, ct.cond, vars)?;
            findReferencedVarsInType(pool, source, ct.then_ty, vars)?;
            findReferencedVarsInType(pool, source, ct.else_ty, vars)?;
        },
        else => {},
    }
}

fn findReferencedVarsInExprList(
    pool: &AstPool,
    source: []const u8,
    range: IdRange,
    vars: *ManagedStringMap<bool>,
): RaiiColError!void {
    const ids = pool.getIdSlice(range);
    let i: usize = 0;
    while (i < ids.len) : (i += 1) {
        findReferencedVarsInExpr(pool, source, ids[i], vars)?;
    }
}

fn findReferencedVarsInObjectFields(
    pool: &AstPool,
    source: []const u8,
    range: IdRange,
    vars: *ManagedStringMap<bool>,
): RaiiColError!void {
    const ids = pool.getIdSlice(range);
    let i: usize = 0;
    while (i < ids.len) : (i += 1) {
        const f = pool.getObjectField(ids[i]);
        findReferencedVarsInExpr(pool, source, f.val, vars)?;
    }
}

fn findReferencedVarsInMatch(
    pool: &AstPool,
    source: []const u8,
    match_id: u32,
    vars: *ManagedStringMap<bool>,
): RaiiColError!void {
    if (match_id == NO_NODE) return;
    const m = pool.getMatchExpr(match_id);
    findReferencedVarsInExpr(pool, source, m.disc, vars)?;
    const arm_ids = pool.getIdSlice(m.arms);
    let i: usize = 0;
    while (i < arm_ids.len) : (i += 1) {
        const arm = pool.getMatchArm(arm_ids[i]);
        findReferencedVarsInPattern(pool, source, arm.pat, vars)?;
        if (arm.guard != NO_NODE) {
            findReferencedVarsInExpr(pool, source, arm.guard, vars)?;
        }
        findReferencedVarsInStmt(pool, source, arm.body, vars)?;
    }
}

pub fn findReferencedVarsInExpr(
    pool: &AstPool,
    source: []const u8,
    expr_id: ExprId,
    vars: *ManagedStringMap<bool>,
): RaiiColError!void {
    if (expr_id == NO_NODE) return;
    const node = pool.getExpr(expr_id);
    switch (node) {
        .Ident id => {
            const name = pool.identText(source, id);
            if (name.len > 0) {
                vars.put(name, true)?;
                if (!isAllIdentChars(name)) {
                    extractWordsFromStr(name, vars)?;
                }
            }
        },
        .Bin b => {
            if (b.op == BinaryOp.Assign && b.left != NO_NODE) {
                switch (pool.getExpr(b.left)) {
                    .Ident lid => {
                        if (std.mem.eql(u8, pool.identText(source, lid), "_")) {
                            findReferencedVarsInExpr(pool, source, b.right, vars)?;
                            return;
                        }
                    },
                    else => {},
                }
            }
            // Iterative left-spine walk avoids Debug stack overflow on long `++` / `||` chains.
            let cur: ExprId = b.left;
            findReferencedVarsInExpr(pool, source, b.right, vars)?;
            while (cur != NO_NODE) {
                switch (pool.getExpr(cur)) {
                    .Bin lb => {
                        findReferencedVarsInExpr(pool, source, lb.right, vars)?;
                        cur = lb.left;
                    },
                    else => {
                        findReferencedVarsInExpr(pool, source, cur, vars)?;
                        break;
                    },
                }
            }
        },
        .Call c => {
            findReferencedVarsInExpr(pool, source, c.callee, vars)?;
            findReferencedVarsInExprList(pool, source, c.args, vars)?;
        },
        .New c => {
            findReferencedVarsInExpr(pool, source, c.callee, vars)?;
            findReferencedVarsInExprList(pool, source, c.args, vars)?;
        },
        .OptCall c => {
            findReferencedVarsInExpr(pool, source, c.callee, vars)?;
            findReferencedVarsInExprList(pool, source, c.args, vars)?;
        },
        .Member mid => {
            findReferencedVarsInExpr(pool, source, pool.getMemberExpr(mid).obj, vars)?;
        },
        .OptMember mid => {
            findReferencedVarsInExpr(pool, source, pool.getMemberExpr(mid).obj, vars)?;
        },
        .Slice s => {
            findReferencedVarsInExpr(pool, source, s.obj, vars)?;
            if (s.start != NO_NODE) findReferencedVarsInExpr(pool, source, s.start, vars)?;
            if (s.end != NO_NODE) findReferencedVarsInExpr(pool, source, s.end, vars)?;
        },
        .Match mid => {
            findReferencedVarsInMatch(pool, source, mid, vars)?;
        },
        .Receive ty_id => {
            if (ty_id != NO_NODE) {
                findReferencedVarsInType(pool, source, ty_id, vars)?;
            }
        },
        .Spawn sid => {
            const sp = pool.getSpawnExpr(sid);
            findReferencedVarsInExpr(pool, source, sp.callee, vars)?;
            findReferencedVarsInExprList(pool, source, sp.args, vars)?;
        },
        .Question q => { findReferencedVarsInExpr(pool, source, q, vars)?; },
        .ErrWrap q => { findReferencedVarsInExpr(pool, source, q, vars)?; },
        .BoxNew q => { findReferencedVarsInExpr(pool, source, q, vars)?; },
        .QuestionFallback qf => {
            findReferencedVarsInExpr(pool, source, qf.expr, vars)?;
            findReferencedVarsInExpr(pool, source, qf.fallback, vars)?;
        },
        .NullCoalesce nc => {
            findReferencedVarsInExpr(pool, source, nc.left, vars)?;
            findReferencedVarsInExpr(pool, source, nc.right, vars)?;
        },
        .Catch cid => {
            const ce = pool.getCatchExpr(cid);
            findReferencedVarsInExpr(pool, source, ce.expr, vars)?;
            findReferencedVarsInStmt(pool, source, ce.body, vars)?;
        },
        .Downcast did => {
            const dc = pool.getDowncastExpr(did);
            findReferencedVarsInExpr(pool, source, dc.obj, vars)?;
            extractWordsFromStr(pool.identText(source, dc.target_ty), vars)?;
        },
        .Array items => {
            findReferencedVarsInExprList(pool, source, items, vars)?;
        },
        .ArrayRepeat ar => {
            findReferencedVarsInExpr(pool, source, ar.val, vars)?;
            findReferencedVarsInExpr(pool, source, ar.count, vars)?;
        },
        .Object fields => {
            findReferencedVarsInObjectFields(pool, source, fields, vars)?;
        },
        .Dict fields => {
            findReferencedVarsInObjectFields(pool, source, fields, vars)?;
        },
        .Index idx => {
            findReferencedVarsInExpr(pool, source, idx.obj, vars)?;
            findReferencedVarsInExpr(pool, source, idx.index, vars)?;
        },
        .EnumInit eid => {
            const ei = pool.getEnumInit(eid);
            extractWordsFromStr(pool.identText(source, ei.enum_name), vars)?;
            if (flds := ei.fields) {
                const fids = pool.getIdSlice(flds);
                let i: usize = 0;
                while (i < fids.len) : (i += 1) {
                    const f = pool.getEnumInitField(fids[i]);
                    findReferencedVarsInExpr(pool, source, f.val, vars)?;
                }
            }
            if (targs := ei.tuple_args) {
                findReferencedVarsInExprList(pool, source, targs, vars)?;
            }
        },
        .Template tid => {
            const tpl = pool.getTemplate(tid);
            findReferencedVarsInExprList(pool, source, tpl.expressions, vars)?;
        },
        .Await a => { findReferencedVarsInExpr(pool, source, a, vars)?; },
        .Move m => { findReferencedVarsInExpr(pool, source, m, vars)?; },
        .Borrow b => { findReferencedVarsInExpr(pool, source, b.expr, vars)?; },
        .Builtin b => { findReferencedVarsInExprList(pool, source, b.args, vars)?; },
        .Arrow aid => {
            const ar = pool.getArrowExpr(aid);
            switch (ar.body) {
                .Expr eid => { findReferencedVarsInExpr(pool, source, eid, vars)?; },
                .Block blk => { findReferencedVarsInBlock(pool, source, blk, vars)?; },
            }
        },
        .ReflectType rt => { findReferencedVarsInType(pool, source, rt.target_ty, vars)?; },
        .TypeVal tv => { findReferencedVarsInType(pool, source, tv.target_ty, vars)?; },
        .ReflectOf ro => { findReferencedVarsInExpr(pool, source, ro.expr, vars)?; },
        .Range r => {
            findReferencedVarsInExpr(pool, source, r.start, vars)?;
            findReferencedVarsInExpr(pool, source, r.end, vars)?;
        },
        .Cast c => {
            findReferencedVarsInExpr(pool, source, c.expr, vars)?;
            findReferencedVarsInType(pool, source, c.target_ty, vars)?;
        },
        .Zig z => {
            extractWordsFromStr(pool.strSlice(source, z.code), vars)?;
        },
        .Deref d => { findReferencedVarsInExpr(pool, source, d, vars)?; },
        .Unwrap d => { findReferencedVarsInExpr(pool, source, d, vars)?; },
        .BitNot d => { findReferencedVarsInExpr(pool, source, d, vars)?; },
        .Neg d => { findReferencedVarsInExpr(pool, source, d, vars)?; },
        .ComptimeExpr d => { findReferencedVarsInExpr(pool, source, d, vars)?; },
        .Unsafe blk => { findReferencedVarsInBlock(pool, source, blk, vars)?; },
        .Comptime blk => { findReferencedVarsInBlock(pool, source, blk, vars)?; },
        .Arena blk => { findReferencedVarsInBlock(pool, source, blk, vars)?; },
        .If iid => {
            const ie = pool.getIfExpr(iid);
            findReferencedVarsInExpr(pool, source, ie.cond, vars)?;
            findReferencedVarsInExpr(pool, source, ie.cons, vars)?;
            if (ie.alt != NO_NODE) {
                findReferencedVarsInExpr(pool, source, ie.alt, vars)?;
            }
        },
        .Break br => {
            if (br.value != NO_NODE) findReferencedVarsInExpr(pool, source, br.value, vars)?;
        },
        .Return ret => {
            if (ret.value != NO_NODE) findReferencedVarsInExpr(pool, source, ret.value, vars)?;
        },
        .LabeledBreak lbid => {
            const lb = pool.getLabeledBreak(lbid);
            if (lb.value != NO_NODE) findReferencedVarsInExpr(pool, source, lb.value, vars)?;
        },
        .LabeledBlock lkid => {
            const lk = pool.getLabeledBlock(lkid);
            findReferencedVarsInBlock(pool, source, lk.block, vars)?;
        },
        .While wh => {
            const ws = pool.getWhileStmt(wh.stmt);
            findReferencedVarsInExpr(pool, source, ws.cond, vars)?;
            if (ws.continue_expr != NO_NODE) {
                findReferencedVarsInExpr(pool, source, ws.continue_expr, vars)?;
            }
            findReferencedVarsInStmt(pool, source, ws.body, vars)?;
            if (wh.else_expr != NO_NODE) {
                findReferencedVarsInExpr(pool, source, wh.else_expr, vars)?;
            }
        },
        .ComptimeMap cm => {
            if (cm.target_ty != NO_NODE) {
                findReferencedVarsInType(pool, source, cm.target_ty, vars)?;
            }
            findReferencedVarsInObjectFields(pool, source, cm.entries, vars)?;
        },
        else => {},
    }
}

pub fn findReferencedVarsInStmt(
    pool: &AstPool,
    source: []const u8,
    stmt_id: StmtId,
    vars: *ManagedStringMap<bool>,
): RaiiColError!void {
    if (stmt_id == NO_NODE) return;
    const st = pool.getStmt(stmt_id);
    switch (st) {
        .Expr eid => { findReferencedVarsInExpr(pool, source, eid, vars)?; },
        .Var vid => {
            const v = pool.getVarDecl(vid);
            if (v.ty != NO_NODE) findReferencedVarsInType(pool, source, v.ty, vars)?;
            if (v.init_expr != NO_NODE) findReferencedVarsInExpr(pool, source, v.init_expr, vars)?;
        },
        .If iid => {
            const is = pool.getIfStmt(iid);
            findReferencedVarsInExpr(pool, source, is.cond, vars)?;
            findReferencedVarsInStmt(pool, source, is.cons, vars)?;
            if (is.alt != NO_NODE) findReferencedVarsInStmt(pool, source, is.alt, vars)?;
        },
        .While wid => {
            const ws = pool.getWhileStmt(wid);
            findReferencedVarsInExpr(pool, source, ws.cond, vars)?;
            if (ws.continue_expr != NO_NODE) {
                findReferencedVarsInExpr(pool, source, ws.continue_expr, vars)?;
            }
            findReferencedVarsInStmt(pool, source, ws.body, vars)?;
        },
        .For fid => {
            const fs = pool.getForStmt(fid);
            findReferencedVarsInPattern(pool, source, fs.pat, vars)?;
            findReferencedVarsInExpr(pool, source, fs.expr, vars)?;
            if (raw := fs.raw_header) {
                extractWordsFromStr(pool.strSlice(source, raw), vars)?;
            }
            findReferencedVarsInStmt(pool, source, fs.body, vars)?;
        },
        .Return r => {
            if (r.arg != NO_NODE) findReferencedVarsInExpr(pool, source, r.arg, vars)?;
        },
        .Break => {},
        .Continue => {},
        .Match mid => { findReferencedVarsInMatch(pool, source, mid, vars)?; },
        .Spawn sid => {
            const sp = pool.getSpawnExpr(sid);
            findReferencedVarsInExpr(pool, source, sp.callee, vars)?;
            findReferencedVarsInExprList(pool, source, sp.args, vars)?;
        },
        .Defer sid => { findReferencedVarsInStmt(pool, source, sid, vars)?; },
        .ErrDefer sid => { findReferencedVarsInStmt(pool, source, sid, vars)?; },
        .ComptimeBlock blk => { findReferencedVarsInBlock(pool, source, blk, vars)?; },
        .Block blk => { findReferencedVarsInBlock(pool, source, blk, vars)?; },
        .UnsafeBlock blk => { findReferencedVarsInBlock(pool, source, blk, vars)?; },
        .ArenaBlock blk => { findReferencedVarsInBlock(pool, source, blk, vars)?; },
        .TryCatch tcid => {
            const tc = pool.getTryCatch(tcid);
            findReferencedVarsInBlock(pool, source, tc.try_block, vars)?;
            if (tc.catch_body != NO_NODE) {
                findReferencedVarsInStmt(pool, source, tc.catch_body, vars)?;
            }
        },
        .Func fid => { findReferencedVarsInFunc(pool, source, fid, vars)?; },
        .Fuzz fzid => {
            const fz = pool.getFuzz(fzid);
            if (fz.param_type != NO_NODE) {
                findReferencedVarsInType(pool, source, fz.param_type, vars)?;
            }
            findReferencedVarsInBlock(pool, source, fz.body, vars)?;
        },
    }
}

fn findReferencedVarsInPatRange(
    pool: &AstPool,
    source: []const u8,
    range: IdRange,
    vars: *ManagedStringMap<bool>,
): RaiiColError!void {
    const ids = pool.getIdSlice(range);
    let i: usize = 0;
    while (i < ids.len) : (i += 1) {
        findReferencedVarsInPattern(pool, source, ids[i], vars)?;
    }
}

fn findReferencedVarsInRangeBound(
    pool: &AstPool,
    source: []const u8,
    b: RangeBound,
    vars: *ManagedStringMap<bool>,
): RaiiColError!void {
    switch (b) {
        .Ident id => { extractWordsFromStr(pool.identText(source, id), vars)?; },
        .NegIdent id => { extractWordsFromStr(pool.identText(source, id), vars)?; },
        .Int => {},
    }
}

pub fn findReferencedVarsInPattern(
    pool: &AstPool,
    source: []const u8,
    pat_id: PatternId,
    vars: *ManagedStringMap<bool>,
): RaiiColError!void {
    if (pat_id == NO_NODE) return;
    const pat = pool.getPattern(pat_id);
    switch (pat) {
        .Array pats => { findReferencedVarsInPatRange(pool, source, pats, vars)?; },
        .Tuple pats => { findReferencedVarsInPatRange(pool, source, pats, vars)?; },
        .Or pats => { findReferencedVarsInPatRange(pool, source, pats, vars)?; },
        .Object props => {
            const ids = pool.getIdSlice(props);
            let i: usize = 0;
            while (i < ids.len) : (i += 1) {
                const p = pool.getObjectPatProp(ids[i]);
                if (p.val != NO_NODE) {
                    findReferencedVarsInPattern(pool, source, p.val, vars)?;
                }
            }
        },
        .Enum epid => {
            const ep = pool.getEnumPattern(epid);
            extractWordsFromStr(pool.identText(source, ep.enum_name), vars)?;
            if (flds := ep.fields) {
                const ids = pool.getIdSlice(flds);
                let i: usize = 0;
                while (i < ids.len) : (i += 1) {
                    const p = pool.getObjectPatProp(ids[i]);
                    if (p.val != NO_NODE) {
                        findReferencedVarsInPattern(pool, source, p.val, vars)?;
                    }
                }
            }
            if (tpats := ep.tuple_pats) {
                findReferencedVarsInPatRange(pool, source, tpats, vars)?;
            }
        },
        .Rest inner => { findReferencedVarsInPattern(pool, source, inner, vars)?; },
        .Err inner => { findReferencedVarsInPattern(pool, source, inner, vars)?; },
        .Range rpid => {
            const rp = pool.getRangePattern(rpid);
            findReferencedVarsInRangeBound(pool, source, rp.start, vars)?;
            findReferencedVarsInRangeBound(pool, source, rp.end, vars)?;
        },
        .Binding bp => {
            findReferencedVarsInPattern(pool, source, bp.subpat, vars)?;
        },
        .TypeMatch tm => {
            findReferencedVarsInType(pool, source, tm.ty, vars)?;
        },
        .Type ty_id => {
            findReferencedVarsInType(pool, source, ty_id, vars)?;
        },
        .Expr eid => {
            findReferencedVarsInExpr(pool, source, eid, vars)?;
        },
        else => {},
    }
}

fn findReferencedVarsInMetaItems(
    pool: &AstPool,
    source: []const u8,
    meta: IdRange,
    vars: *ManagedStringMap<bool>,
): RaiiColError!void {
    const mids = pool.getIdSlice(meta);
    let i: usize = 0;
    while (i < mids.len) : (i += 1) {
        const m = pool.getMetaItem(mids[i]);
        extractWordsFromStr(pool.identText(source, m.name), vars)?;
        const aids = pool.getIdSlice(m.args);
        let j: usize = 0;
        while (j < aids.len) : (j += 1) {
            const arg = pool.getMetaArg(aids[j]);
            switch (arg) {
                .Positional eid => { findReferencedVarsInExpr(pool, source, eid, vars)?; },
                .Named na => { findReferencedVarsInExpr(pool, source, na.val, vars)?; },
            }
        }
    }
}

fn findReferencedVarsInGenericParams(
    pool: &AstPool,
    source: []const u8,
    params: IdRange,
    vars: *ManagedStringMap<bool>,
): RaiiColError!void {
    const gids = pool.getIdSlice(params);
    let i: usize = 0;
    while (i < gids.len) : (i += 1) {
        const gp = pool.getGenericParam(gids[i]);
        switch (gp) {
            .Type tp => {
                const bids = pool.getIdSlice(tp.bounds);
                let j: usize = 0;
                while (j < bids.len) : (j += 1) {
                    const b = pool.getIdent(bids[j]);
                    extractWordsFromStr(pool.identText(source, b), vars)?;
                }
            },
            .Const cp => {
                findReferencedVarsInType(pool, source, cp.ty, vars)?;
            },
        }
    }
}

pub fn findReferencedVarsInFunc(
    pool: &AstPool,
    source: []const u8,
    func_id: FuncId,
    vars: *ManagedStringMap<bool>,
): RaiiColError!void {
    if (func_id == NO_NODE) return;
    const f = pool.getFunc(func_id);
    findReferencedVarsInMetaItems(pool, source, f.meta, vars)?;
    findReferencedVarsInGenericParams(pool, source, f.generic_params, vars)?;
    const pids = pool.getIdSlice(f.params);
    let i: usize = 0;
    while (i < pids.len) : (i += 1) {
        const p = pool.getParam(pids[i]);
        findReferencedVarsInType(pool, source, p.ty, vars)?;
    }
    if (f.return_type != NO_NODE) {
        findReferencedVarsInType(pool, source, f.return_type, vars)?;
    }
    findReferencedVarsInBlock(pool, source, f.body, vars)?;
}

pub fn findReferencedVarsInClass(
    pool: &AstPool,
    source: []const u8,
    class_id: ClassId,
    vars: *ManagedStringMap<bool>,
): RaiiColError!void {
    if (class_id == NO_NODE) return;
    const c = pool.getClass(class_id);
    findReferencedVarsInMetaItems(pool, source, c.meta, vars)?;
    findReferencedVarsInGenericParams(pool, source, c.generic_params, vars)?;
    const imp_ids = pool.getIdSlice(c.implements);
    let i: usize = 0;
    while (i < imp_ids.len) : (i += 1) {
        const imp = pool.getIdent(imp_ids[i]);
        extractWordsFromStr(pool.identText(source, imp), vars)?;
    }
    if (ext := c.extends) {
        extractWordsFromStr(pool.identText(source, ext), vars)?;
    }
    const fids = pool.getIdSlice(c.fields);
    let fi: usize = 0;
    while (fi < fids.len) : (fi += 1) {
        const f = pool.getField(fids[fi]);
        findReferencedVarsInType(pool, source, f.ty, vars)?;
        if (f.default_expr != NO_NODE) {
            findReferencedVarsInExpr(pool, source, f.default_expr, vars)?;
        }
    }
    const mids = pool.getIdSlice(c.methods);
    let mi: usize = 0;
    while (mi < mids.len) : (mi += 1) {
        findReferencedVarsInFunc(pool, source, mids[mi], vars)?;
    }
    const zids = pool.getIdSlice(c.extra_zig);
    let zi: usize = 0;
    while (zi < zids.len) : (zi += 1) {
        extractWordsFromStr(pool.strSlice(source, pool.getStr(zids[zi])), vars)?;
    }
    const nids = pool.getIdSlice(c.nested_classes);
    let ni: usize = 0;
    while (ni < nids.len) : (ni += 1) {
        findReferencedVarsInClass(pool, source, nids[ni], vars)?;
    }
    const tids = pool.getIdSlice(c.test_blocks);
    let ti: usize = 0;
    while (ti < tids.len) : (ti += 1) {
        const tb = pool.getContainerTest(tids[ti]);
        findReferencedVarsInBlock(pool, source, tb.body, vars)?;
    }
}

fn findReferencedVarsInMethodSigs(
    pool: &AstPool,
    source: []const u8,
    methods: IdRange,
    vars: *ManagedStringMap<bool>,
): RaiiColError!void {
    const mids = pool.getIdSlice(methods);
    let i: usize = 0;
    while (i < mids.len) : (i += 1) {
        const m = pool.getMethodSig(mids[i]);
        const pids = pool.getIdSlice(m.params);
        let j: usize = 0;
        while (j < pids.len) : (j += 1) {
            const p = pool.getParam(pids[j]);
            findReferencedVarsInType(pool, source, p.ty, vars)?;
        }
        if (m.return_type != NO_NODE) {
            findReferencedVarsInType(pool, source, m.return_type, vars)?;
        }
    }
}

pub fn findReferencedVarsInDecl(
    pool: &AstPool,
    source: []const u8,
    decl_id: DeclId,
    vars: *ManagedStringMap<bool>,
): RaiiColError!void {
    if (decl_id == NO_NODE) return;
    const decl = pool.getDecl(decl_id);
    switch (decl) {
        .Func fid => { findReferencedVarsInFunc(pool, source, fid, vars)?; },
        .Class cid => { findReferencedVarsInClass(pool, source, cid, vars)?; },
        .Trait tid => {
            const t = pool.getTrait(tid);
            findReferencedVarsInMetaItems(pool, source, t.meta, vars)?;
            findReferencedVarsInMethodSigs(pool, source, t.methods, vars)?;
        },
        .Impl iid => {
            const imp = pool.getImpl(iid);
            extractWordsFromStr(pool.identText(source, imp.trait_name), vars)?;
            extractWordsFromStr(pool.identText(source, imp.target_name), vars)?;
            const mids = pool.getIdSlice(imp.methods);
            let i: usize = 0;
            while (i < mids.len) : (i += 1) {
                findReferencedVarsInFunc(pool, source, mids[i], vars)?;
            }
        },
        .Enum eid => {
            const e = pool.getEnum(eid);
            findReferencedVarsInMetaItems(pool, source, e.meta, vars)?;
            if (e.tag_type != NO_NODE) {
                findReferencedVarsInType(pool, source, e.tag_type, vars)?;
            }
            const vids = pool.getIdSlice(e.variants);
            let vi: usize = 0;
            while (vi < vids.len) : (vi += 1) {
                const v = pool.getEnumVariant(vids[vi]);
                if (flds := v.fields) {
                    const fids = pool.getIdSlice(flds);
                    let fi: usize = 0;
                    while (fi < fids.len) : (fi += 1) {
                        const f = pool.getField(fids[fi]);
                        findReferencedVarsInType(pool, source, f.ty, vars)?;
                        if (f.default_expr != NO_NODE) {
                            findReferencedVarsInExpr(pool, source, f.default_expr, vars)?;
                        }
                    }
                }
                if (v.value != NO_NODE) findReferencedVarsInExpr(pool, source, v.value, vars)?;
                if (v.tuple_type != NO_NODE) findReferencedVarsInType(pool, source, v.tuple_type, vars)?;
                if (fe := v.from_err) {
                    extractWordsFromStr(pool.identText(source, fe), vars)?;
                }
            }
            const mids = pool.getIdSlice(e.methods);
            let mi: usize = 0;
            while (mi < mids.len) : (mi += 1) {
                findReferencedVarsInFunc(pool, source, mids[mi], vars)?;
            }
            const zids = pool.getIdSlice(e.extra_zig);
            let zi: usize = 0;
            while (zi < zids.len) : (zi += 1) {
                extractWordsFromStr(pool.strSlice(source, pool.getStr(zids[zi])), vars)?;
            }
            const tids = pool.getIdSlice(e.test_blocks);
            let ti: usize = 0;
            while (ti < tids.len) : (ti += 1) {
                const tb = pool.getContainerTest(tids[ti]);
                findReferencedVarsInBlock(pool, source, tb.body, vars)?;
            }
        },
        .Interface ifid => {
            const iface = pool.getInterface(ifid);
            findReferencedVarsInMethodSigs(pool, source, iface.methods, vars)?;
        },
        .ErrorSet esid => {
            const es = pool.getErrorSet(esid);
            const uids = pool.getIdSlice(es.unions);
            let i: usize = 0;
            while (i < uids.len) : (i += 1) {
                extractWordsFromStr(pool.strSlice(source, pool.getStr(uids[i])), vars)?;
            }
        },
        .Meta mdid => {
            const md = pool.getMetaDef(mdid);
            findReferencedVarsInMetaItems(pool, source, md.meta, vars)?;
            const pids = pool.getIdSlice(md.params);
            let i: usize = 0;
            while (i < pids.len) : (i += 1) {
                const p = pool.getMetaParam(pids[i]);
                findReferencedVarsInType(pool, source, p.ty, vars)?;
                if (p.default_expr != NO_NODE) {
                    findReferencedVarsInExpr(pool, source, p.default_expr, vars)?;
                }
            }
        },
        .Dec ddid => {
            const dd = pool.getDecDef(ddid);
            findReferencedVarsInMetaItems(pool, source, dd.meta, vars)?;
            const pids = pool.getIdSlice(dd.params);
            let i: usize = 0;
            while (i < pids.len) : (i += 1) {
                const p = pool.getParam(pids[i]);
                findReferencedVarsInType(pool, source, p.ty, vars)?;
            }
            if (dd.return_type != NO_NODE) {
                findReferencedVarsInType(pool, source, dd.return_type, vars)?;
            }
            findReferencedVarsInBlock(pool, source, dd.body, vars)?;
        },
        .Macro macid => {
            const mac = pool.getMacroDef(macid);
            findReferencedVarsInMetaItems(pool, source, mac.meta, vars)?;
            const pids = pool.getIdSlice(mac.params);
            let i: usize = 0;
            while (i < pids.len) : (i += 1) {
                const p = pool.getParam(pids[i]);
                findReferencedVarsInType(pool, source, p.ty, vars)?;
            }
            if (mac.return_type != NO_NODE) {
                findReferencedVarsInType(pool, source, mac.return_type, vars)?;
            }
            findReferencedVarsInBlock(pool, source, mac.body, vars)?;
            const mids = pool.getIdSlice(mac.methods);
            let mi: usize = 0;
            while (mi < mids.len) : (mi += 1) {
                findReferencedVarsInFunc(pool, source, mids[mi], vars)?;
            }
        },
        .TypeAlias taid => {
            const ta = pool.getTypeAlias(taid);
            findReferencedVarsInType(pool, source, ta.target_ty, vars)?;
        },
        .CfgIf cfgid => {
            const cfg = pool.getCfgIf(cfgid);
            findReferencedVarsInExpr(pool, source, cfg.cond, vars)?;
            findReferencedVarsInCfgItems(pool, source, cfg.then_items, vars)?;
            findReferencedVarsInCfgItems(pool, source, cfg.else_items, vars)?;
        },
        .CInclude => {},
        .Fuzz fzid => {
            const fz = pool.getFuzz(fzid);
            if (fz.param_type != NO_NODE) {
                findReferencedVarsInType(pool, source, fz.param_type, vars)?;
            }
            findReferencedVarsInBlock(pool, source, fz.body, vars)?;
        },
    }
}

fn findReferencedVarsInCfgItems(
    pool: &AstPool,
    source: []const u8,
    items: IdRange,
    vars: *ManagedStringMap<bool>,
): RaiiColError!void {
    const ids = pool.getIdSlice(items);
    let i: usize = 0;
    while (i < ids.len) : (i += 1) {
        const it = pool.getItem(ids[i]);
        switch (it) {
            .Decl did => { findReferencedVarsInDecl(pool, source, did, vars)?; },
            .Stmt sid => { findReferencedVarsInStmt(pool, source, sid, vars)?; },
            else => {},
        }
    }
}

/// Collects all identifiers and namespace prefixes referenced in non-Import items of `module`.
pub fn collectModuleReferencedIdents(
    alloc: std.mem.Allocator,
    pool: &AstPool,
    source: []const u8,
    module: Module,
): RaiiColError!ManagedStringMap<bool> {
    let vars = ManagedStringMap<bool>.init(alloc);
    const ids = pool.getIdSlice(module.body);
    let i: usize = 0;
    while (i < ids.len) : (i += 1) {
        const item = pool.getItem(ids[i]);
        switch (item) {
            .Import => {},
            .Decl did => { findReferencedVarsInDecl(pool, source, did, &vars)?; },
            .Stmt sid => { findReferencedVarsInStmt(pool, source, sid, &vars)?; },
            .Export eid => {
                const exp = pool.getExport(eid);
                if (exp.source == null) {
                    const sids = pool.getIdSlice(exp.specifiers);
                    let j: usize = 0;
                    while (j < sids.len) : (j += 1) {
                        const sp = pool.getExportSpec(sids[j]);
                        const name = pool.identText(source, sp.local);
                        if (name.len > 0) {
                            vars.put(name, true)?;
                        }
                    }
                }
            },
        }
    }
    return vars;
}

pub fn findReferencedVarsInBlock(
    pool: &AstPool,
    source: []const u8,
    block: BlockStmt,
    vars: *ManagedStringMap<bool>,
): RaiiColError!void {
    const sids = pool.getIdSlice(block.body);
    let i: usize = 0;
    while (i < sids.len) : (i += 1) {
        findReferencedVarsInStmt(pool, source, sids[i], vars)?;
    }
}

// ============================================================================
// Declared Variable & Pattern Identifier Extraction
// ============================================================================

pub fn extractIdentsFromPat(
    pool: &AstPool,
    source: []const u8,
    pat_id: PatternId,
    vars: *ManagedStringMap<bool>,
): RaiiColError!void {
    if (pat_id == NO_NODE) return;
    const pat = pool.getPattern(pat_id);
    switch (pat) {
        .Ident id => {
            const name = pool.identText(source, id);
            if (name.len > 0) vars.put(name, true)?;
        },
        .Array pats => { extractIdentsFromPatRange(pool, source, pats, vars)?; },
        .Tuple pats => { extractIdentsFromPatRange(pool, source, pats, vars)?; },
        .Or pats => { extractIdentsFromPatRange(pool, source, pats, vars)?; },
        .Object props => {
            const pids = pool.getIdSlice(props);
            let i: usize = 0;
            while (i < pids.len) : (i += 1) {
                const p = pool.getObjectPatProp(pids[i]);
                const kname = pool.identText(source, p.key);
                if (!std.mem.eql(u8, kname, "*")) {
                    if (p.val != NO_NODE) {
                        extractIdentsFromPat(pool, source, p.val, vars)?;
                    } else if (kname.len > 0) {
                        vars.put(kname, true)?;
                    }
                }
            }
        },
        .Rest inner => { extractIdentsFromPat(pool, source, inner, vars)?; },
        .Binding bp => {
            const name = pool.identText(source, bp.ident);
            if (name.len > 0) vars.put(name, true)?;
            extractIdentsFromPat(pool, source, bp.subpat, vars)?;
        },
        .TypeMatch tm => {
            const name = pool.identText(source, tm.ident);
            if (name.len > 0) vars.put(name, true)?;
        },
        else => {},
    }
}

fn extractIdentsFromPatRange(
    pool: &AstPool,
    source: []const u8,
    range: IdRange,
    vars: *ManagedStringMap<bool>,
): RaiiColError!void {
    const ids = pool.getIdSlice(range);
    let i: usize = 0;
    while (i < ids.len) : (i += 1) {
        extractIdentsFromPat(pool, source, ids[i], vars)?;
    }
}

fn collectDeclaredVarsInto(
    pool: &AstPool,
    source: []const u8,
    block: BlockStmt,
    vars: *ManagedStringMap<bool>,
): RaiiColError!void {
    const sids = pool.getIdSlice(block.body);
    let i: usize = 0;
    while (i < sids.len) : (i += 1) {
        const st = pool.getStmt(sids[i]);
        switch (st) {
            .Var vid => {
                const v = pool.getVarDecl(vid);
                if (v.pat != NO_NODE) {
                    switch (pool.getPattern(v.pat)) {
                        .Ident id => {
                            const name = pool.identText(source, id);
                            if (name.len > 0) vars.put(name, true)?;
                        },
                        else => {},
                    }
                }
            },
            .Func fid => {
                const name = pool.identText(source, pool.getFunc(fid).ident);
                if (name.len > 0) vars.put(name, true)?;
            },
            .Block b => { collectDeclaredVarsInto(pool, source, b, vars)?; },
            .UnsafeBlock b => { collectDeclaredVarsInto(pool, source, b, vars)?; },
            .TryCatch tcid => {
                const tc = pool.getTryCatch(tcid);
                collectDeclaredVarsInto(pool, source, tc.try_block, vars)?;
                if (tc.catch_body != NO_NODE) {
                    switch (pool.getStmt(tc.catch_body)) {
                        .Block b => { collectDeclaredVarsInto(pool, source, b, vars)?; },
                        else => {},
                    }
                }
            },
            .If iid => {
                const is = pool.getIfStmt(iid);
                if (is.cons != NO_NODE) {
                    switch (pool.getStmt(is.cons)) {
                        .Block b => { collectDeclaredVarsInto(pool, source, b, vars)?; },
                        else => {},
                    }
                }
                if (is.alt != NO_NODE) {
                    switch (pool.getStmt(is.alt)) {
                        .Block b => { collectDeclaredVarsInto(pool, source, b, vars)?; },
                        else => {},
                    }
                }
            },
            .For fid => {
                const fs = pool.getForStmt(fid);
                extractIdentsFromPat(pool, source, fs.pat, vars)?;
                if (fs.body != NO_NODE) {
                    switch (pool.getStmt(fs.body)) {
                        .Block b => { collectDeclaredVarsInto(pool, source, b, vars)?; },
                        else => {},
                    }
                }
            },
            else => {},
        }
    }
}

pub fn getDeclaredVarsInBlock(
    alloc: std.mem.Allocator,
    pool: &AstPool,
    source: []const u8,
    block: BlockStmt,
): RaiiColError!ManagedStringMap<bool> {
    let vars = ManagedStringMap<bool>.init(alloc);
    collectDeclaredVarsInto(pool, source, block, &vars)?;
    return vars;
}

// ============================================================================
// Structured Module Walk Summary (Identifiers, Calls, Imports, Declarations)
// ============================================================================

/// High-level summary collected in a single indexed AST pass over `Module` + `AstPool`.
pub struct AstWalkSummary {
    pub references: ManagedStringMap<bool>,
    pub declarations: ManagedStringMap<bool>,
    pub calls: ManagedStringMap<bool>,
    pub imports: ManagedStringMap<bool>,

    pub static fn init(alloc: std.mem.Allocator): AstWalkSummary {
        return AstWalkSummary{
            references: ManagedStringMap<bool>.init(alloc),
            declarations: ManagedStringMap<bool>.init(alloc),
            calls: ManagedStringMap<bool>.init(alloc),
            imports: ManagedStringMap<bool>.init(alloc),
        };
    }

    ~init() {
        _.references.~init();
        _.declarations.~init();
        _.calls.~init();
        _.imports.~init();
    }
}

fn recordCallTarget(
    pool: &AstPool,
    source: []const u8,
    callee: ExprId,
    calls: *ManagedStringMap<bool>,
): RaiiColError!void {
    if (callee == NO_NODE) return;
    switch (pool.getExpr(callee)) {
        .Ident id => {
            const name = pool.identText(source, id);
            if (name.len > 0) calls.put(name, true)?;
        },
        .Member mid => {
            const m = pool.getMemberExpr(mid);
            const prop = pool.identText(source, m.prop);
            if (prop.len > 0) calls.put(prop, true)?;
        },
        .OptMember mid => {
            const m = pool.getMemberExpr(mid);
            const prop = pool.identText(source, m.prop);
            if (prop.len > 0) calls.put(prop, true)?;
        },
        else => {},
    }
}

fn walkExprCalls(
    pool: &AstPool,
    source: []const u8,
    expr_id: ExprId,
    calls: *ManagedStringMap<bool>,
): RaiiColError!void {
    if (expr_id == NO_NODE) return;
    switch (pool.getExpr(expr_id)) {
        .Call c => {
            recordCallTarget(pool, source, c.callee, calls)?;
            walkExprCalls(pool, source, c.callee, calls)?;
            walkExprRangeCalls(pool, source, c.args, calls)?;
        },
        .OptCall c => {
            recordCallTarget(pool, source, c.callee, calls)?;
            walkExprCalls(pool, source, c.callee, calls)?;
            walkExprRangeCalls(pool, source, c.args, calls)?;
        },
        .New c => {
            recordCallTarget(pool, source, c.callee, calls)?;
            walkExprCalls(pool, source, c.callee, calls)?;
            walkExprRangeCalls(pool, source, c.args, calls)?;
        },
        .Spawn sid => {
            const sp = pool.getSpawnExpr(sid);
            recordCallTarget(pool, source, sp.callee, calls)?;
            walkExprCalls(pool, source, sp.callee, calls)?;
            walkExprRangeCalls(pool, source, sp.args, calls)?;
        },
        .Bin b => {
            walkExprCalls(pool, source, b.left, calls)?;
            walkExprCalls(pool, source, b.right, calls)?;
        },
        .Member mid => { walkExprCalls(pool, source, pool.getMemberExpr(mid).obj, calls)?; },
        .OptMember mid => { walkExprCalls(pool, source, pool.getMemberExpr(mid).obj, calls)?; },
        .Slice s => {
            walkExprCalls(pool, source, s.obj, calls)?;
            walkExprCalls(pool, source, s.start, calls)?;
            walkExprCalls(pool, source, s.end, calls)?;
        },
        .Match mid => {
            const m = pool.getMatchExpr(mid);
            walkExprCalls(pool, source, m.disc, calls)?;
            const aids = pool.getIdSlice(m.arms);
            let i: usize = 0;
            while (i < aids.len) : (i += 1) {
                const arm = pool.getMatchArm(aids[i]);
                walkExprCalls(pool, source, arm.guard, calls)?;
                walkStmtCalls(pool, source, arm.body, calls)?;
            }
        },
        .Question e => { walkExprCalls(pool, source, e, calls)?; },
        .ErrWrap e => { walkExprCalls(pool, source, e, calls)?; },
        .BoxNew e => { walkExprCalls(pool, source, e, calls)?; },
        .Await e => { walkExprCalls(pool, source, e, calls)?; },
        .Move e => { walkExprCalls(pool, source, e, calls)?; },
        .Deref e => { walkExprCalls(pool, source, e, calls)?; },
        .Unwrap e => { walkExprCalls(pool, source, e, calls)?; },
        .BitNot e => { walkExprCalls(pool, source, e, calls)?; },
        .Neg e => { walkExprCalls(pool, source, e, calls)?; },
        .ComptimeExpr e => { walkExprCalls(pool, source, e, calls)?; },
        .Borrow b => { walkExprCalls(pool, source, b.expr, calls)?; },
        .QuestionFallback qf => {
            walkExprCalls(pool, source, qf.expr, calls)?;
            walkExprCalls(pool, source, qf.fallback, calls)?;
        },
        .NullCoalesce nc => {
            walkExprCalls(pool, source, nc.left, calls)?;
            walkExprCalls(pool, source, nc.right, calls)?;
        },
        .Catch cid => {
            const ce = pool.getCatchExpr(cid);
            walkExprCalls(pool, source, ce.expr, calls)?;
            walkStmtCalls(pool, source, ce.body, calls)?;
        },
        .Array items => { walkExprRangeCalls(pool, source, items, calls)?; },
        .ArrayRepeat ar => {
            walkExprCalls(pool, source, ar.val, calls)?;
            walkExprCalls(pool, source, ar.count, calls)?;
        },
        .Object flds => { walkObjectFieldCalls(pool, source, flds, calls)?; },
        .Dict flds => { walkObjectFieldCalls(pool, source, flds, calls)?; },
        .Index idx => {
            walkExprCalls(pool, source, idx.obj, calls)?;
            walkExprCalls(pool, source, idx.index, calls)?;
        },
        .Arrow aid => {
            const ar = pool.getArrowExpr(aid);
            switch (ar.body) {
                .Expr eid => { walkExprCalls(pool, source, eid, calls)?; },
                .Block blk => { walkBlockCalls(pool, source, blk, calls)?; },
            }
        },
        .Builtin b => { walkExprRangeCalls(pool, source, b.args, calls)?; },
        .Cast c => { walkExprCalls(pool, source, c.expr, calls)?; },
        .Unsafe blk => { walkBlockCalls(pool, source, blk, calls)?; },
        .Comptime blk => { walkBlockCalls(pool, source, blk, calls)?; },
        .Arena blk => { walkBlockCalls(pool, source, blk, calls)?; },
        .If iid => {
            const ie = pool.getIfExpr(iid);
            walkExprCalls(pool, source, ie.cond, calls)?;
            walkExprCalls(pool, source, ie.cons, calls)?;
            walkExprCalls(pool, source, ie.alt, calls)?;
        },
        .LabeledBlock lkid => {
            walkBlockCalls(pool, source, pool.getLabeledBlock(lkid).block, calls)?;
        },
        else => {},
    }
}

fn walkExprRangeCalls(
    pool: &AstPool,
    source: []const u8,
    range: IdRange,
    calls: *ManagedStringMap<bool>,
): RaiiColError!void {
    const ids = pool.getIdSlice(range);
    let i: usize = 0;
    while (i < ids.len) : (i += 1) {
        walkExprCalls(pool, source, ids[i], calls)?;
    }
}

fn walkObjectFieldCalls(
    pool: &AstPool,
    source: []const u8,
    range: IdRange,
    calls: *ManagedStringMap<bool>,
): RaiiColError!void {
    const ids = pool.getIdSlice(range);
    let i: usize = 0;
    while (i < ids.len) : (i += 1) {
        walkExprCalls(pool, source, pool.getObjectField(ids[i]).val, calls)?;
    }
}

fn walkBlockCalls(
    pool: &AstPool,
    source: []const u8,
    block: BlockStmt,
    calls: *ManagedStringMap<bool>,
): RaiiColError!void {
    const sids = pool.getIdSlice(block.body);
    let i: usize = 0;
    while (i < sids.len) : (i += 1) {
        walkStmtCalls(pool, source, sids[i], calls)?;
    }
}

fn walkStmtCalls(
    pool: &AstPool,
    source: []const u8,
    stmt_id: StmtId,
    calls: *ManagedStringMap<bool>,
): RaiiColError!void {
    if (stmt_id == NO_NODE) return;
    switch (pool.getStmt(stmt_id)) {
        .Expr eid => { walkExprCalls(pool, source, eid, calls)?; },
        .Var vid => { walkExprCalls(pool, source, pool.getVarDecl(vid).init_expr, calls)?; },
        .Return r => { walkExprCalls(pool, source, r.arg, calls)?; },
        .If iid => {
            const is = pool.getIfStmt(iid);
            walkExprCalls(pool, source, is.cond, calls)?;
            walkStmtCalls(pool, source, is.cons, calls)?;
            walkStmtCalls(pool, source, is.alt, calls)?;
        },
        .While wid => {
            const ws = pool.getWhileStmt(wid);
            walkExprCalls(pool, source, ws.cond, calls)?;
            walkStmtCalls(pool, source, ws.body, calls)?;
        },
        .For fid => {
            const fs = pool.getForStmt(fid);
            walkExprCalls(pool, source, fs.expr, calls)?;
            walkStmtCalls(pool, source, fs.body, calls)?;
        },
        .Match mid => {
            const m = pool.getMatchExpr(mid);
            walkExprCalls(pool, source, m.disc, calls)?;
            const aids = pool.getIdSlice(m.arms);
            let i: usize = 0;
            while (i < aids.len) : (i += 1) {
                const arm = pool.getMatchArm(aids[i]);
                walkExprCalls(pool, source, arm.guard, calls)?;
                walkStmtCalls(pool, source, arm.body, calls)?;
            }
        },
        .Spawn sid => {
            const sp = pool.getSpawnExpr(sid);
            recordCallTarget(pool, source, sp.callee, calls)?;
            walkExprCalls(pool, source, sp.callee, calls)?;
            walkExprRangeCalls(pool, source, sp.args, calls)?;
        },
        .Defer sid => { walkStmtCalls(pool, source, sid, calls)?; },
        .ErrDefer sid => { walkStmtCalls(pool, source, sid, calls)?; },
        .ComptimeBlock blk => { walkBlockCalls(pool, source, blk, calls)?; },
        .Block blk => { walkBlockCalls(pool, source, blk, calls)?; },
        .UnsafeBlock blk => { walkBlockCalls(pool, source, blk, calls)?; },
        .ArenaBlock blk => { walkBlockCalls(pool, source, blk, calls)?; },
        .TryCatch tcid => {
            const tc = pool.getTryCatch(tcid);
            walkBlockCalls(pool, source, tc.try_block, calls)?;
            walkStmtCalls(pool, source, tc.catch_body, calls)?;
        },
        .Func fid => { walkBlockCalls(pool, source, pool.getFunc(fid).body, calls)?; },
        .Fuzz fzid => { walkBlockCalls(pool, source, pool.getFuzz(fzid).body, calls)?; },
        else => {},
    }
}

fn recordDeclSummary(
    pool: &AstPool,
    source: []const u8,
    decl_id: DeclId,
    summary: *AstWalkSummary,
): RaiiColError!void {
    if (decl_id == NO_NODE) return;
    switch (pool.getDecl(decl_id)) {
        .Func fid => {
            const f = pool.getFunc(fid);
            const name = pool.identText(source, f.ident);
            if (name.len > 0) summary.declarations.put(name, true)?;
            walkBlockCalls(pool, source, f.body, &summary.calls)?;
        },
        .Class cid => {
            const c = pool.getClass(cid);
            const name = pool.identText(source, c.ident);
            if (name.len > 0) summary.declarations.put(name, true)?;
            const mids = pool.getIdSlice(c.methods);
            let i: usize = 0;
            while (i < mids.len) : (i += 1) {
                walkBlockCalls(pool, source, pool.getFunc(mids[i]).body, &summary.calls)?;
            }
        },
        .Trait tid => {
            const name = pool.identText(source, pool.getTrait(tid).ident);
            if (name.len > 0) summary.declarations.put(name, true)?;
        },
        .Enum eid => {
            const e = pool.getEnum(eid);
            const name = pool.identText(source, e.ident);
            if (name.len > 0) summary.declarations.put(name, true)?;
            const mids = pool.getIdSlice(e.methods);
            let i: usize = 0;
            while (i < mids.len) : (i += 1) {
                walkBlockCalls(pool, source, pool.getFunc(mids[i]).body, &summary.calls)?;
            }
        },
        .Interface ifid => {
            const name = pool.identText(source, pool.getInterface(ifid).ident);
            if (name.len > 0) summary.declarations.put(name, true)?;
        },
        .ErrorSet esid => {
            const name = pool.identText(source, pool.getErrorSet(esid).ident);
            if (name.len > 0) summary.declarations.put(name, true)?;
        },
        .TypeAlias taid => {
            const name = pool.identText(source, pool.getTypeAlias(taid).ident);
            if (name.len > 0) summary.declarations.put(name, true)?;
        },
        .Impl iid => {
            const imp = pool.getImpl(iid);
            const mids = pool.getIdSlice(imp.methods);
            let i: usize = 0;
            while (i < mids.len) : (i += 1) {
                walkBlockCalls(pool, source, pool.getFunc(mids[i]).body, &summary.calls)?;
            }
        },
        else => {},
    }
}

/// Walks an entire `Module` and populates `AstWalkSummary` (references, declarations, calls, imports).
pub fn walkModuleSummary(
    alloc: std.mem.Allocator,
    pool: &AstPool,
    source: []const u8,
    module: Module,
): RaiiColError!AstWalkSummary {
    let summary = AstWalkSummary.init(alloc);
    const ids = pool.getIdSlice(module.body);
    let i: usize = 0;
    while (i < ids.len) : (i += 1) {
        const item = pool.getItem(ids[i]);
        switch (item) {
            .Import iid => {
                const imp = pool.getImport(iid);
                const src = pool.strSlice(source, imp.source);
                if (src.len > 0) summary.imports.put(src, true)?;
            },
            .Export eid => {
                const exp = pool.getExport(eid);
                if (sref := exp.source) {
                    const src = pool.strSlice(source, sref);
                    if (src.len > 0) summary.imports.put(src, true)?;
                } else {
                    const sids = pool.getIdSlice(exp.specifiers);
                    let j: usize = 0;
                    while (j < sids.len) : (j += 1) {
                        const sp = pool.getExportSpec(sids[j]);
                        const name = pool.identText(source, sp.local);
                        if (name.len > 0) summary.references.put(name, true)?;
                    }
                }
            },
            .Decl did => {
                findReferencedVarsInDecl(pool, source, did, &summary.references)?;
                recordDeclSummary(pool, source, did, &summary)?;
            },
            .Stmt sid => {
                findReferencedVarsInStmt(pool, source, sid, &summary.references)?;
                walkStmtCalls(pool, source, sid, &summary.calls)?;
                switch (pool.getStmt(sid)) {
                    .Var vid => {
                        const v = pool.getVarDecl(vid);
                        extractIdentsFromPat(pool, source, v.pat, &summary.declarations)?;
                    },
                    else => {},
                }
            },
        }
    }
    return summary;
}
