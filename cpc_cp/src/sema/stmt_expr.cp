// cpc_cp/src/sema/stmt_expr.cp
// 1:1 lossless port of statement analysis from `cpc/src/sema/stmt_expr.rs`:
// Block scoping & NLL checks, `let`/`const` type checking & RAII discard guard,
// `if`/`while`/`for` null-narrowing & capture bindings, `return` type & dangling-receiver
// checks, `defer`/`errdefer` move snapshots, `match` arm checking, `try`/`catch`,
// and inner function analysis.

import std from "std";
import { ManagedVec, ManagedStringMap, RaiiColError } from "cap:col";
import { Span, NO_NODE } from "../span.cp";
import {
    IdRange, ExprId, StmtId, PatternId, BlockStmt, VarDeclKind, IterMode,
} from "../ast.cp";
import {
    SemaTypeId, NO_SEMA_TYPE, SemaStr, SemaErrorKind,
    TY_U8, TY_VOID, TY_ANY, TY_UNKNOWN, TY_AUTO, TY_NEVER,
} from "./types.cp";
import { Analyzer, SymbolKind, VarState, OwnershipState } from "./state.cp";
import {
    emitTypeMismatch, emitUseOfMovedValue,
} from "./diag.cp";
import { canCoerce } from "./coerce.cp";
import { analyzePattern, hoistInnerFuncs } from "./coerce_ext.cp";
import {
    inferKnownLength, extractNotNullVars, extractIsNullVars,
    isScalarUninitTrackable, stmtDiverges, checkBlockNllBorrows,
    checkMatchExhaustiveness,
} from "./safety.cp";
import {
    cloneStringSet, restoreStringSet, extendStringSet,
    checkStrictRaiiType, checkDiscardedRaii,
    emitDanglingValueReceiverReturn, emitHalfOpenCharSwitchRange,
} from "./safety_raii.cp";
import { inferExprType, tryInferExprType } from "./type_infer.cp";
import { analyzeExprImpl } from "./expr_check.cp";
import { bindMatchPattern, bindForPattern } from "./decl.cp";

// ============================================================================
// Receiver Escape & Character Range Helpers
// ============================================================================

fn exprIsReceiverRoot(az: *Analyzer, expr_id: ExprId): bool {
    if (expr_id == NO_NODE) return false;
    switch (az.pool.getExpr(expr_id)) {
        .Ident => |id| {
            const nm = az.pool.identText(az.source, id);
            return std.mem.eql(u8, nm, "_") || std.mem.eql(u8, nm, "this") || std.mem.eql(u8, nm, "self");
        },
        .Member => |mid| return exprIsReceiverRoot(az, az.pool.getMemberExpr(mid).obj),
        .OptMember => |mid| return exprIsReceiverRoot(az, az.pool.getMemberExpr(mid).obj),
        .Index => |idx| return exprIsReceiverRoot(az, idx.obj),
        .Slice => |sl| return exprIsReceiverRoot(az, sl.obj),
        else => return false,
    }
}

fn exprTakesAddrOfReceiver(az: *Analyzer, expr_id: ExprId): bool {
    if (expr_id == NO_NODE) return false;
    switch (az.pool.getExpr(expr_id)) {
        .Borrow => |b| return exprIsReceiverRoot(az, b.expr),
        .Object => |range| {
            const fids = az.pool.getIdSlice(range);
            let i: usize = 0;
            while (i < fids.len) : (i += 1) {
                if (exprTakesAddrOfReceiver(az, az.pool.getObjectField(fids[i]).val)) return true;
            }
            return false;
        },
        .Dict => |range| {
            const fids = az.pool.getIdSlice(range);
            let i: usize = 0;
            while (i < fids.len) : (i += 1) {
                if (exprTakesAddrOfReceiver(az, az.pool.getObjectField(fids[i]).val)) return true;
            }
            return false;
        },
        .ComptimeMap => |cm| {
            const fids = az.pool.getIdSlice(cm.entries);
            let i: usize = 0;
            while (i < fids.len) : (i += 1) {
                if (exprTakesAddrOfReceiver(az, az.pool.getObjectField(fids[i]).val)) return true;
            }
            return false;
        },
        .EnumInit => |ei_id| {
            const ei = az.pool.getEnumInit(ei_id);
            if (fs := ei.fields) {
                const fids = az.pool.getIdSlice(fs);
                let i: usize = 0;
                while (i < fids.len) : (i += 1) {
                    if (exprTakesAddrOfReceiver(az, az.pool.getEnumInitField(fids[i]).val)) return true;
                }
            }
            if (ts := ei.tuple_args) {
                const tids = az.pool.getIdSlice(ts);
                let i: usize = 0;
                while (i < tids.len) : (i += 1) {
                    if (exprTakesAddrOfReceiver(az, tids[i])) return true;
                }
            }
            return false;
        },
        .New => |c| return anyExprTakesAddr(az, c.args),
        .Call => |c| return anyExprTakesAddr(az, c.args),
        .OptCall => |c| return anyExprTakesAddr(az, c.args),
        .Array => |range| return anyExprTakesAddr(az, range),
        .If => |iid| {
            const ie = az.pool.getIfExpr(iid);
            return exprTakesAddrOfReceiver(az, ie.cons) || exprTakesAddrOfReceiver(az, ie.alt);
        },
        else => return false,
    }
}

fn anyExprTakesAddr(az: *Analyzer, range: IdRange): bool {
    const ids = az.pool.getIdSlice(range);
    let i: usize = 0;
    while (i < ids.len) : (i += 1) {
        if (exprTakesAddrOfReceiver(az, ids[i])) return true;
    }
    return false;
}

pub fn checkHalfOpenCharPattern(az: *Analyzer, pat_id: PatternId, span: Span): RaiiColError!void {
    if (pat_id == NO_NODE) return;
    switch (az.pool.getPattern(pat_id)) {
        .Range => |rid| {
            const rp = az.pool.getRangePattern(rid);
            if (!rp.inclusive) {
                switch (rp.start) {
                    .Int => |a| {
                        switch (rp.end) {
                            .Int => |b| {
                                const is_char_range = (a == 48 && b == 57)
                                    || (a == 97 && b == 122)
                                    || (a == 65 && b == 90)
                                    || (a == 97 && b == 102)
                                    || (a == 65 && b == 70);
                                if (is_char_range) {
                                    emitHalfOpenCharSwitchRange(az, a as u8, b as u8, span)?;
                                }
                            },
                            else => {},
                        }
                    },
                    else => {},
                }
            }
        },
        .Or => |range| {
            const pids = az.pool.getIdSlice(range);
            let i: usize = 0;
            while (i < pids.len) : (i += 1) {
                checkHalfOpenCharPattern(az, pids[i], span)?;
            }
        },
        else => {},
    }
}

fn defineNarrowedVars(az: *Analyzer, vars: []const SemaStr, span: Span): RaiiColError!void {
    let i: usize = 0;
    while (i < vars.len) : (i += 1) {
        const nm = az.ty_pool.strSlice(vars[i]);
        if (sym := az.lookup(nm)) {
            switch (sym) {
                .Var => |vs| {
                    const unwrapped = az.ty_pool.unwrapOptional(vs.ty)?;
                    let updated = vs;
                    updated.ty = unwrapped;
                    az.define(nm, SymbolKind{ Var: updated }, span)?;
                },
                else => {},
            }
        }
    }
}

// ============================================================================
// Block & Expression Public Entry Points
// ============================================================================

pub fn analyzeExpr(az: *Analyzer, expr_id: ExprId): RaiiColError!SemaTypeId {
    const before = az.error_count;
    const ty = inferExprType(az, expr_id)?;
    if (az.error_count == before) {
        * = analyzeExprImpl(az, expr_id)?;
    }
    return ty;
}

pub fn analyzeBlock(az: *Analyzer, block: BlockStmt): RaiiColError!bool {
    az.enterScope()?;
    hoistInnerFuncs(az, block.body)?;
    const count = block.body.len as usize;
    let ok = true;
    let i: usize = 0;
    while (i < count) : (i += 1) {
        const sid = az.pool.extra_ids.items[(block.body.start as usize) + i];
        if (!analyzeStmt(az, sid)?) ok = false;
    }
    checkBlockNllBorrows(az, block.body)?;
    az.exitScope();
    return ok;
}

// ============================================================================
// Statement Analysis (`analyzeStmt`)
// ============================================================================

pub fn analyzeStmt(az: *Analyzer, stmt_id: StmtId): RaiiColError!bool {
    if (stmt_id == NO_NODE) return true;
    switch (az.pool.getStmt(stmt_id)) {
        .Var => |vid| return analyzeVarStmt(az, vid),
        .Expr => |eid| {
            const before = az.error_count;
            * = inferExprType(az, eid)?;
            if (az.error_count > before) return false;
            return analyzeExprImpl(az, eid);
        },
        .Block => |b| return analyzeBlock(az, b),
        .ComptimeBlock => |b| return analyzeBlock(az, b),
        .UnsafeBlock => |b| {
            az.enterUnsafe();
            const res = analyzeBlock(az, b)?;
            az.exitUnsafe();
            return res;
        },
        .ArenaBlock => |b| return analyzeBlock(az, b),
        .Fuzz => |fzid| {
            const f = az.pool.getFuzz(fzid);
            az.enterScope()?;
            const p_ty = if (f.param_type != NO_NODE) az.astTypeToSemaType(f.param_type)? else az.ty_pool.mkSlice(TY_U8)?;
            az.define(az.pool.strSlice(az.source, f.param_name), SymbolKind{
                Var: VarState{ ty: p_ty, kind: VarDeclKind.Const, decl_span: f.span },
            }, f.span)?;
            const ok = analyzeBlock(az, f.body)?;
            az.exitScope();
            return ok;
        },
        .Defer => |sid| {
            let saved_moved = cloneStringSet(az.alloc, &az.moved_vars)?;
            const ok = analyzeStmt(az, sid)?;
            restoreStringSet(&az.moved_vars, &saved_moved)?;
            return ok;
        },
        .ErrDefer => |sid| {
            let saved_moved = cloneStringSet(az.alloc, &az.moved_vars)?;
            const ok = analyzeStmt(az, sid)?;
            restoreStringSet(&az.moved_vars, &saved_moved)?;
            return ok;
        },
        .If => |iid| return analyzeIfStmt(az, iid),
        .While => |wid| return analyzeWhileStmt(az, wid),
        .For => |fid| return analyzeForStmt(az, fid),
        .Return => |r| return analyzeReturnStmt(az, r),
        .Break, .Continue => return true,
        .Match => |mid| return analyzeMatchStmt(az, mid),
        .TryCatch => |tid| return analyzeTryCatchStmt(az, tid),
        .Func => |fn_id| return analyzeInnerFuncStmt(az, fn_id),
        else => return true,
    }
}

fn analyzeVarStmt(az: *Analyzer, vid: u32): RaiiColError!bool {
    const v = az.pool.getVarDecl(vid);
    if (v.is_extern) {
        const ty = if (v.ty != NO_NODE) az.astTypeToSemaType(v.ty)? else TY_UNKNOWN;
        return analyzePattern(az, v.pat, ty, v.kind);
    }

    let inferred_ty: SemaTypeId = TY_UNKNOWN;
    if (v.init_expr != NO_NODE) {
        let pre_rec_name = SemaStr.empty();
        if (az.pool.getExpr(v.init_expr) == .Arrow && v.pat != NO_NODE) {
            switch (az.pool.getPattern(v.pat)) {
                .Ident => |ident| {
                    const nm = az.pool.identText(az.source, ident);
                    if (!az.isDefinedInCurrentScope(nm)) {
                        const pre_ty = if (v.ty != NO_NODE) az.astTypeToSemaType(v.ty)? else TY_ANY;
                        az.define(nm, SymbolKind{
                            Var: VarState{ ty: pre_ty, kind: v.kind, is_mut: v.kind == VarDeclKind.Let, decl_span: ident.span },
                        }, ident.span)?;
                        pre_rec_name = az.ty_pool.internStr(nm)?;
                    }
                },
                else => {},
            }
        }

        const before = az.error_count;
        inferred_ty = inferExprType(az, v.init_expr)?;
        let init_ok = az.error_count == before;
        if (init_ok) {
            init_ok = analyzeExprImpl(az, v.init_expr)?;
        }
        // Remove temporary pre-bound recursive arrow name before analyzePattern binds it cleanly
        if (!pre_rec_name.isEmpty() && az.scopes.len > 1 && az.scope_entries.len > 0) {
            const top_frame = az.scopes.items[az.scopes.len - 1];
            const last_idx = az.scope_entries.len - 1;
            if (last_idx >= (top_frame.sym_start as usize)
                && std.mem.eql(u8, az.ty_pool.strSlice(az.scope_entries.items[last_idx].name), az.ty_pool.strSlice(pre_rec_name)))
            {
                * = az.scope_entries.pop();
            }
        }
        if (!init_ok) return false;
    }

    let final_ty = inferred_ty;
    if (v.ty != NO_NODE) {
        if (az.strict_raii && !az.isInUnsafe()) {
            checkStrictRaiiType(az, v.ty, v.span)?;
        }
        const target_ty = az.astTypeToSemaType(v.ty)?;
        if (v.init_expr != NO_NODE) {
            if (!canCoerce(az, target_ty, inferred_ty, v.init_expr)) {
                emitTypeMismatch(az, target_ty, inferred_ty, v.span)?;
                return false;
            }
        }
        final_ty = target_ty;
    }

    // Reject discarding an owned RAII value via `* = expr;`
    if (v.pat != NO_NODE && az.pool.getPattern(v.pat) == .Wildcard && v.init_expr != NO_NODE) {
        if (az.pool.getExpr(v.init_expr) != .Ident) {
            if (!checkDiscardedRaii(az, final_ty, v.span)?) return false;
        }
    }

    if (!analyzePattern(az, v.pat, final_ty, v.kind)?) return false;

    if (v.pat != NO_NODE) {
        switch (az.pool.getPattern(v.pat)) {
            .Ident => |ident| {
                const vname = az.pool.identText(az.source, ident);
                * = az.moved_vars.remove(vname);
                let is_undef_init = false;
                if (v.init_expr != NO_NODE) {
                    switch (az.pool.getExpr(v.init_expr)) {
                        .Lit => |lit| { is_undef_init = lit == .Undefined; },
                        .Ident => |iid| { is_undef_init = std.mem.eql(u8, az.pool.identText(az.source, iid), "undefined"); },
                        else => {},
                    }
                }
                if (is_undef_init && isScalarUninitTrackable(az, final_ty)) {
                    az.uninit_vars.put(vname, 1)?;
                } else {
                    * = az.uninit_vars.remove(vname);
                }
                const ft = az.ty_pool.get(final_ty);
                let is_borrow_init = false;
                if (v.init_expr != NO_NODE) {
                    const ie = az.pool.getExpr(v.init_expr);
                    is_borrow_init = ie == .Borrow || ie == .Slice;
                }
                if (ft == .BorrowType || ft == .RawPtr || ft == .ManyRawPtr || ft == .CPtr || is_borrow_init) {
                    az.local_borrow_vars.put(vname, 1)?;
                }
                if (klen := inferKnownLength(az, final_ty, v.init_expr)) {
                    az.setKnownLength(vname, klen)?;
                }
                if (v.kind == VarDeclKind.Const && v.init_expr != NO_NODE) {
                    if (cval := az.evalIntExpr(v.init_expr)) {
                        az.setConstInt(vname, cval)?;
                    }
                    let handled_vec = false;
                    switch (az.pool.getExpr(v.init_expr)) {
                        .Builtin => |b| {
                            if (std.mem.eql(u8, az.pool.strSlice(az.source, b.name), "@Vector")) {
                                az.type_aliases.put(vname, az.ty_pool.mkRef("@Vector(alias)")?)?;
                                handled_vec = true;
                            }
                        },
                        else => {},
                    }
                    if (!handled_vec) {
                        if (alias_ty := az.extractConstTypeAlias(v.init_expr)?) {
                            az.type_aliases.put(vname, alias_ty)?;
                        }
                    }
                }
            },
            else => {},
        }
    }
    return true;
}

fn analyzeIfStmt(az: *Analyzer, iid: u32): RaiiColError!bool {
    const s = az.pool.getIfStmt(iid);
    const before = az.error_count;
    * = inferExprType(az, s.cond)?;
    if (az.error_count > before) return false;
    if (!analyzeExprImpl(az, s.cond)?) return false;

    let not_null = ManagedVec<SemaStr>.init(az.alloc);
    let is_null = ManagedVec<SemaStr>.init(az.alloc);
    extractNotNullVars(az, s.cond, &not_null)?;
    extractIsNullVars(az, s.cond, &is_null)?;

    let old_moved = cloneStringSet(az.alloc, &az.moved_vars)?;
    let before_uninit = cloneStringSet(az.alloc, &az.uninit_vars)?;

    let ok = true;
    if (cap := s.capture) {
        az.enterScope()?;
        const ckind = if (s.is_ptr_capture) VarDeclKind.Let else VarDeclKind.Const;
        az.define(az.pool.identText(az.source, cap), SymbolKind{
            Var: VarState{ ty: TY_ANY, kind: ckind, is_mut: s.is_ptr_capture, decl_span: cap.span },
        }, cap.span)?;
        if (!analyzeStmt(az, s.cons)?) ok = false;
        az.exitScope();
    } else if (not_null.len > 0) {
        az.enterScope()?;
        defineNarrowedVars(az, not_null.asSlice(), s.span)?;
        if (!analyzeStmt(az, s.cons)?) ok = false;
        az.exitScope();
    } else {
        if (!analyzeStmt(az, s.cons)?) ok = false;
    }

    let moved_cons = cloneStringSet(az.alloc, &az.moved_vars)?;
    let cons_uninit = cloneStringSet(az.alloc, &az.uninit_vars)?;
    restoreStringSet(&az.moved_vars, &old_moved)?;
    restoreStringSet(&az.uninit_vars, &before_uninit)?;

    let post_moved = cloneStringSet(az.alloc, &old_moved)?;
    const msc = moved_cons.slotCount();
    let mi: usize = 0;
    while (mi < msc) : (mi += 1) {
        if (moved_cons.isOccupied(mi)) {
            const k = moved_cons.keyAt(mi);
            if (az.lookup(k) != null) post_moved.put(k, 1)?;
        }
    }

    if (s.alt != NO_NODE) {
        if (is_null.len > 0) {
            az.enterScope()?;
            defineNarrowedVars(az, is_null.asSlice(), s.span)?;
            if (!analyzeStmt(az, s.alt)?) ok = false;
            az.exitScope();
        } else {
            if (!analyzeStmt(az, s.alt)?) ok = false;
        }
        let alt_uninit = cloneStringSet(az.alloc, &az.uninit_vars)?;
        if (stmtDiverges(az, s.cons)) {
            restoreStringSet(&az.uninit_vars, &alt_uninit)?;
        } else if (stmtDiverges(az, s.alt)) {
            restoreStringSet(&az.uninit_vars, &cons_uninit)?;
        } else {
            restoreStringSet(&az.uninit_vars, &cons_uninit)?;
            extendStringSet(&az.uninit_vars, &alt_uninit)?;
        }
        const asc = az.moved_vars.slotCount();
        let ai: usize = 0;
        while (ai < asc) : (ai += 1) {
            if (az.moved_vars.isOccupied(ai)) {
                const k = az.moved_vars.keyAt(ai);
                if (az.lookup(k) != null) post_moved.put(k, 1)?;
            }
        }
    } else {
        restoreStringSet(&az.uninit_vars, &before_uninit)?;
    }

    restoreStringSet(&az.moved_vars, &post_moved)?;
    return ok;
}

fn analyzeWhileStmt(az: *Analyzer, wid: u32): RaiiColError!bool {
    const w = az.pool.getWhileStmt(wid);
    const before = az.error_count;
    * = inferExprType(az, w.cond)?;
    if (az.error_count > before) return false;
    if (!analyzeExprImpl(az, w.cond)?) return false;

    let before_uninit = cloneStringSet(az.alloc, &az.uninit_vars)?;
    let not_null = ManagedVec<SemaStr>.init(az.alloc);
    extractNotNullVars(az, w.cond, &not_null)?;

    az.enterLoop();
    let ok = true;
    if (cap := w.capture) {
        az.enterScope()?;
        const ckind = if (w.is_ptr_capture) VarDeclKind.Let else VarDeclKind.Const;
        az.define(az.pool.identText(az.source, cap), SymbolKind{
            Var: VarState{ ty: TY_ANY, kind: ckind, is_mut: w.is_ptr_capture, decl_span: cap.span },
        }, cap.span)?;
        if (w.continue_expr != NO_NODE) {
            const cb = az.error_count;
            * = inferExprType(az, w.continue_expr)?;
            if (az.error_count > cb || !analyzeExprImpl(az, w.continue_expr)?) ok = false;
        }
        if (ok && !analyzeStmt(az, w.body)?) ok = false;
        az.exitScope();
    } else if (not_null.len > 0) {
        az.enterScope()?;
        defineNarrowedVars(az, not_null.asSlice(), w.span)?;
        if (w.continue_expr != NO_NODE) {
            const cb = az.error_count;
            * = inferExprType(az, w.continue_expr)?;
            if (az.error_count > cb || !analyzeExprImpl(az, w.continue_expr)?) ok = false;
        }
        if (ok && !analyzeStmt(az, w.body)?) ok = false;
        az.exitScope();
    } else {
        if (w.continue_expr != NO_NODE) {
            const cb = az.error_count;
            * = inferExprType(az, w.continue_expr)?;
            if (az.error_count > cb || !analyzeExprImpl(az, w.continue_expr)?) ok = false;
        }
        if (ok && !analyzeStmt(az, w.body)?) ok = false;
    }
    az.exitLoop();
    restoreStringSet(&az.uninit_vars, &before_uninit)?;
    return ok;
}

fn analyzeForStmt(az: *Analyzer, fid: u32): RaiiColError!bool {
    const f = az.pool.getForStmt(fid);
    let before_uninit = cloneStringSet(az.alloc, &az.uninit_vars)?;

    if (f.raw_header != null) {
        az.enterScope()?;
        az.enterLoop();
        if (f.pat != NO_NODE) {
            switch (az.pool.getPattern(f.pat)) {
                .Ident => |id| {
                    const txt = az.pool.identText(az.source, id);
                    let pos: usize = 0;
                    while (pos <= txt.len) {
                        let end = pos;
                        while (end < txt.len && txt[end] != ',') : (end += 1) {}
                        let part = std.mem.trim(u8, txt[pos..end], " \t");
                        while (part.len > 0 && part[0] == '*') { part = std.mem.trimStart(u8, part[1..], " \t"); }
                        if (part.len > 0) {
                            az.define(part, SymbolKind{
                                Var: VarState{ ty: TY_ANY, kind: VarDeclKind.Let, is_mut: true, decl_span: id.span },
                            }, id.span)?;
                        }
                        if (end >= txt.len) break;
                        pos = end + 1;
                    }
                },
                else => {},
            }
        }
        const ok = analyzeForBody(az, f.body)?;
        az.exitLoop();
        az.exitScope();
        restoreStringSet(&az.uninit_vars, &before_uninit)?;
        return ok;
    }

    const before = az.error_count;
    const coll_ty = inferExprType(az, f.expr)?;
    if (az.error_count > before) {
        restoreStringSet(&az.uninit_vars, &before_uninit)?;
        return false;
    }
    if (!analyzeExprImpl(az, f.expr)?) {
        restoreStringSet(&az.uninit_vars, &before_uninit)?;
        return false;
    }

    let coll_name = SemaStr.empty();
    if (f.expr != NO_NODE) {
        switch (az.pool.getExpr(f.expr)) {
            .Ident => |id| {
                const nm = az.pool.identText(az.source, id);
                if (az.moved_vars.contains(nm)) {
                    emitUseOfMovedValue(az, nm, id.span)?;
                    restoreStringSet(&az.uninit_vars, &before_uninit)?;
                    return false;
                }
                if (f.mode == IterMode.Move) az.moved_vars.put(nm, 1)?;
                coll_name = az.ty_pool.internStr(nm)?;
            },
            else => {},
        }
    }

    const elem_ty = switch (az.ty_pool.get(coll_ty)) {
        .Slice => |inner| inner,
        .FixedArray => |fa| fa.elem,
        else => TY_ANY,
    };

    if (!coll_name.isEmpty() && f.mode != IterMode.Move) {
        az.loop_borrowed_vars.put(az.ty_pool.strSlice(coll_name), 1)?;
    }

    az.enterScope()?;
    az.enterLoop();
    let ok = bindForPattern(az, f.pat, elem_ty)?;
    if (ok) {
        ok = analyzeForBody(az, f.body)?;
    }
    az.exitLoop();
    az.exitScope();

    if (!coll_name.isEmpty() && f.mode != IterMode.Move) {
        * = az.loop_borrowed_vars.remove(az.ty_pool.strSlice(coll_name));
    }
    restoreStringSet(&az.uninit_vars, &before_uninit)?;
    return ok;
}

fn analyzeForBody(az: *Analyzer, body_id: StmtId): RaiiColError!bool {
    if (body_id == NO_NODE) return true;
    switch (az.pool.getStmt(body_id)) {
        .Block => |b| {
            const count = b.body.len as usize;
            let i: usize = 0;
            while (i < count) : (i += 1) {
                const sid = az.pool.extra_ids.items[(b.body.start as usize) + i];
                if (!analyzeStmt(az, sid)?) return false;
            }
            return true;
        },
        else => return analyzeStmt(az, body_id),
    }
}

fn isErrorReturnValue(az: *Analyzer, ret_ty: SemaTypeId, arg_ty: SemaTypeId, arg_expr: ExprId): bool {
    const rt = az.ty_pool.get(ret_ty);
    if (rt != .ErrorUnion && rt != .ResultType) return false;
    if (arg_expr != NO_NODE) {
        const ae = az.pool.getExpr(arg_expr);
        if (ae == .ErrWrap || ae == .EnumInit) return true;
        switch (ae) {
            .Member => |mid| {
                const mem = az.pool.getMemberExpr(mid);
                if (mem.obj != NO_NODE) {
                    switch (az.pool.getExpr(mem.obj)) {
                        .Ident => |oid| {
                            const onm = az.pool.identText(az.source, oid);
                            if (std.mem.eql(u8, onm, "error") || az.enums.contains(onm)) return true;
                        },
                        else => {},
                    }
                }
            },
            else => {},
        }
    }
    switch (az.ty_pool.get(arg_ty)) {
        .Ref => |s| {
            const nm = az.ty_pool.strSlice(s);
            if (az.enums.contains(nm) || std.mem.eql(u8, nm, "Error") || std.mem.eql(u8, nm, "Err")) return true;
            switch (rt) {
                .ResultType => |res| {
                    if (res.err_kind == SemaErrorKind.Named && std.mem.eql(u8, az.ty_pool.strSlice(res.err_name), nm)) return true;
                },
                else => {},
            }
        },
        else => {},
    }
    return false;
}

fn analyzeReturnStmt(az: *Analyzer, r: anytype): RaiiColError!bool {
    if (r.arg != NO_NODE) {
        if (az.current_method_is_value_receiver && exprTakesAddrOfReceiver(az, r.arg)) {
            emitDanglingValueReceiverReturn(az, r.span)?;
        }
        const before = az.error_count;
        const arg_ty = inferExprType(az, r.arg)?;
        if (az.error_count > before) return false;
        if (!analyzeExprImpl(az, r.arg)?) return false;

        if (az.current_return_ty != NO_SEMA_TYPE
            && az.current_return_ty != TY_VOID
            && az.current_return_ty != TY_ANY
            && az.current_return_ty != TY_UNKNOWN
            && az.current_return_ty != TY_AUTO
            && arg_ty != TY_ANY
            && arg_ty != TY_UNKNOWN
            && arg_ty != TY_AUTO
            && arg_ty != TY_NEVER)
        {
            if (!canCoerce(az, az.current_return_ty, arg_ty, r.arg)
                && !isErrorReturnValue(az, az.current_return_ty, arg_ty, r.arg))
            {
                emitTypeMismatch(az, az.current_return_ty, arg_ty, r.span)?;
                return false;
            }
        }
    }
    return true;
}

fn analyzeMatchStmt(az: *Analyzer, mid: u32): RaiiColError!bool {
    const m = az.pool.getMatchExpr(mid);
    const before = az.error_count;
    * = inferExprType(az, m.disc)?;
    if (az.error_count > before) return false;
    if (!analyzeExprImpl(az, m.disc)?) return false;
    if (!checkMatchExhaustiveness(az, mid)?) return false;

    let before_uninit = cloneStringSet(az.alloc, &az.uninit_vars)?;
    let has_wildcard = false;
    const arm_count = m.arms.len as usize;
    let wi: usize = 0;
    while (wi < arm_count) : (wi += 1) {
        const arm = az.pool.getMatchArm(az.pool.extra_ids.items[(m.arms.start as usize) + wi]);
        if (arm.guard == NO_NODE && arm.pat != NO_NODE && az.pool.getPattern(arm.pat) == .Wildcard) {
            has_wildcard = true;
            break;
        }
    }

    let merged_uninit = ManagedStringMap<u8>.init(az.alloc);
    let ok = true;
    let i: usize = 0;
    while (i < arm_count) : (i += 1) {
        const arm = az.pool.getMatchArm(az.pool.extra_ids.items[(m.arms.start as usize) + i]);
        restoreStringSet(&az.uninit_vars, &before_uninit)?;
        checkHalfOpenCharPattern(az, arm.pat, arm.span)?;
        az.enterScope()?;
        if (!bindMatchPattern(az, arm.pat)?) ok = false;
        if (cap := arm.capture) {
            az.define(az.pool.identText(az.source, cap), SymbolKind{
                Var: VarState{ ty: TY_ANY, kind: VarDeclKind.Let, is_mut: true, decl_span: cap.span },
            }, cap.span)?;
        }
        if (arm.guard != NO_NODE) {
            const gb = az.error_count;
            * = inferExprType(az, arm.guard)?;
            if (az.error_count > gb || !analyzeExprImpl(az, arm.guard)?) ok = false;
        }
        if (arm.body != NO_NODE) {
            switch (az.pool.getStmt(arm.body)) {
                .Block => |b| {
                    const bcnt = b.body.len as usize;
                    let bi: usize = 0;
                    while (bi < bcnt) : (bi += 1) {
                        const sid = az.pool.extra_ids.items[(b.body.start as usize) + bi];
                        if (!analyzeStmt(az, sid)?) ok = false;
                    }
                    checkBlockNllBorrows(az, b.body)?;
                },
                else => {
                    if (!analyzeStmt(az, arm.body)?) ok = false;
                },
            }
        }
        if (has_wildcard && !stmtDiverges(az, arm.body)) {
            extendStringSet(&merged_uninit, &az.uninit_vars)?;
        }
        az.exitScope();
    }

    if (has_wildcard) {
        restoreStringSet(&az.uninit_vars, &merged_uninit)?;
    } else {
        restoreStringSet(&az.uninit_vars, &before_uninit)?;
    }
    return ok;
}

fn analyzeTryCatchStmt(az: *Analyzer, tid: u32): RaiiColError!bool {
    const tc = az.pool.getTryCatch(tid);
    az.try_depth += 1;
    const try_ok = analyzeBlock(az, tc.try_block)?;
    if (az.try_depth > 0) az.try_depth -= 1;
    if (!try_ok) return false;

    if (tc.catch_body != NO_NODE) {
        az.enterScope()?;
        if (ev := tc.err_ident) {
            az.define(az.pool.identText(az.source, ev), SymbolKind{
                Var: VarState{ ty: TY_ANY, kind: VarDeclKind.Let, is_mut: tc.is_err_mut, decl_span: ev.span },
            }, ev.span)?;
        }
        const ok = analyzeStmt(az, tc.catch_body)?;
        az.exitScope();
        return ok;
    }
    return true;
}

fn analyzeInnerFuncStmt(az: *Analyzer, fn_id: u32): RaiiColError!bool {
    const f = az.pool.getFunc(fn_id);
    * = az.registerFuncFromAst(fn_id)?;

    const old_async = az.current_fn_is_async;
    const old_unsafe = az.current_fn_is_unsafe;
    const old_ret = az.current_return_ty;
    const old_try = az.try_depth;
    let old_uninit = cloneStringSet(az.alloc, &az.uninit_vars)?;
    az.uninit_vars.clearRetainingCapacity();

    az.current_fn_is_async = f.is_async;
    az.current_fn_is_unsafe = f.is_unsafe;
    az.current_return_ty = if (f.return_type != NO_NODE) az.astTypeToSemaType(f.return_type)? else NO_SEMA_TYPE;
    az.try_depth = 0;

    az.enterScope()?;
    const pids = az.pool.getIdSlice(f.params);
    let pi: usize = 0;
    while (pi < pids.len) : (pi += 1) {
        const p = az.pool.getParam(pids[pi]);
        const pty = az.astTypeToSemaType(p.ty)?;
        az.define(az.pool.identText(az.source, p.ident), SymbolKind{
            Var: VarState{ ty: pty, kind: VarDeclKind.Let, is_mut: p.is_mut, is_param: true, decl_span: p.ident.span },
        }, p.ident.span)?;
    }
    hoistInnerFuncs(az, f.body.body)?;
    const count = f.body.body.len as usize;
    let ok = true;
    let i: usize = 0;
    while (i < count) : (i += 1) {
        const sid = az.pool.extra_ids.items[(f.body.body.start as usize) + i];
        if (!analyzeStmt(az, sid)?) ok = false;
    }
    checkBlockNllBorrows(az, f.body.body)?;
    az.exitScope();

    az.current_fn_is_async = old_async;
    az.current_fn_is_unsafe = old_unsafe;
    az.current_return_ty = old_ret;
    az.try_depth = old_try;
    restoreStringSet(&az.uninit_vars, &old_uninit)?;
    return ok;
}
