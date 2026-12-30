// cpc_cp/src/codegen/borrow.cp
// Public borrow-checking, fast-path pre-scan, NLL last-use computation, and RAII
// lifecycle facade (`cpc/src/codegen/borrow.rs` 1:1).
// Exports exact cross-module contract signatures:
//   - checkBorrowOnExpr(cg: *Codegen, expr_id: ExprId): RaiiColError!void
//   - emitScopeDrops(cg: *Codegen): RaiiColError!void
//   - emitVarRaiiDefer(cg: *Codegen, var_name: []const u8, ty_id: TypeId): RaiiColError!void
//   - emitCaptureRaiiDeinit(cg: *Codegen, cap_name: []const u8, ty_id: TypeId): RaiiColError!void

import { ManagedStringMap, RaiiColError } from "cap:col";
import { NO_NODE } from "../span.cp";
import {
    IdRange, BlockStmt, StmtId, TypeId, ExprId, BinaryOp, IterMode,
} from "../ast.cp";
import { findReferencedVarsInExpr } from "../ast_visitor.cp";
import { Codegen } from "./state.cp";
import {
    typeRefDepth, emitScopeDropsImpl, emitVarRaiiDeferImpl, emitCaptureRaiiDeinitImpl,
} from "./borrow_raii.cp";
import { checkBorrowOnExprImpl } from "./borrow_check.cp";

// ============================================================================
// Required Public Cross-Module Contract Entry Points
// ============================================================================

/// Validates borrow, move, mutability, and loop-lock invariants on an expression.
pub fn checkBorrowOnExpr(cg: *Codegen, expr_id: ExprId): RaiiColError!void {
    return checkBorrowOnExprImpl(cg, expr_id);
}

/// Emits scope-exit RAII cleanup for the current lexical scope frame.
pub fn emitScopeDrops(cg: *Codegen): RaiiColError!void {
    return emitScopeDropsImpl(cg);
}

/// Emits drop-flag move tracking (`var __x_moved = false; defer if (!__x_moved) ...`)
/// and `~init()` / `~errinit()` teardown hooks for an owned local variable.
pub fn emitVarRaiiDefer(cg: *Codegen, var_name: []const u8, ty_id: TypeId): RaiiColError!void {
    return emitVarRaiiDeferImpl(cg, var_name, ty_id);
}

/// Emits optional-capture rvalue RAII deinit (`if (v := makeOwned())` / `while (v := next())`).
pub fn emitCaptureRaiiDeinit(cg: *Codegen, cap_name: []const u8, ty_id: TypeId): RaiiColError!void {
    return emitCaptureRaiiDeinitImpl(cg, cap_name, ty_id);
}

// ============================================================================
// Borrow Checker Fast-Path / Slow-Path Pre-Scan
// ============================================================================

pub fn fnNeedsFullBorrowAnalysis(
    cg: *Codegen,
    params_range: IdRange,
    ret_ty: TypeId,
    body_range: IdRange,
): bool {
    if (ret_ty != NO_NODE && typeContainsBorrowOrRef(cg, ret_ty)) {
        return true;
    }
    const pids = cg.pool.getIdSlice(params_range);
    let i: usize = 0;
    while (i < pids.len) : (i += 1) {
        const p = cg.pool.getParam(pids[i]);
        if (p.is_mut || p.is_move || typeContainsBorrowOrRef(cg, p.ty)) {
            return true;
        }
        if (p.default_expr != NO_NODE && exprNeedsFullBorrowAnalysis(cg, p.default_expr)) {
            return true;
        }
    }
    return stmtsNeedFullBorrowAnalysis(cg, body_range);
}

fn typeContainsBorrowOrRef(cg: *Codegen, ty_id: TypeId): bool {
    if (ty_id == NO_NODE) return false;
    if (typeRefDepth(cg, ty_id) > 0) return true;
    switch (cg.pool.getType(ty_id)) {
        .Tuple => |ts| {
            const ids = cg.pool.getIdSlice(ts);
            let i: usize = 0;
            while (i < ids.len) : (i += 1) {
                if (typeContainsBorrowOrRef(cg, ids[i])) return true;
            }
            return false;
        },
        .Object => |fs| {
            const fids = cg.pool.getIdSlice(fs);
            let i: usize = 0;
            while (i < fids.len) : (i += 1) {
                if (typeContainsBorrowOrRef(cg, cg.pool.getField(fids[i]).ty)) return true;
            }
            return false;
        },
        .Aligned => |al| return typeContainsBorrowOrRef(cg, al.inner),
        .Conditional => |ct| {
            return exprNeedsFullBorrowAnalysis(cg, ct.cond)
                || typeContainsBorrowOrRef(cg, ct.then_ty)
                || typeContainsBorrowOrRef(cg, ct.else_ty);
        },
        .Map, .Dict, .Set, .Shared, .BoxDyn, .BareDyn,
        .CStr, .Fn, .CFn, .Any, .Unknown => return true,
        else => return false,
    }
}

fn stmtsNeedFullBorrowAnalysis(cg: *Codegen, range: IdRange): bool {
    const sids = cg.pool.getIdSlice(range);
    let i: usize = 0;
    while (i < sids.len) : (i += 1) {
        if (stmtNeedsFullBorrowAnalysis(cg, sids[i])) return true;
    }
    return false;
}

fn stmtNeedsFullBorrowAnalysis(cg: *Codegen, sid: StmtId): bool {
    if (sid == NO_NODE) return false;
    switch (cg.pool.getStmt(sid)) {
        .Expr => |e| return exprNeedsFullBorrowAnalysis(cg, e),
        .Var => |vid| {
            const v = cg.pool.getVarDecl(vid);
            if (v.ty != NO_NODE && typeContainsBorrowOrRef(cg, v.ty)) return true;
            return v.init_expr != NO_NODE && exprNeedsFullBorrowAnalysis(cg, v.init_expr);
        },
        .Return => |r| return r.arg != NO_NODE && exprNeedsFullBorrowAnalysis(cg, r.arg),
        .Break, .Continue => return false,
        .If => |iid| {
            const ifs = cg.pool.getIfStmt(iid);
            return ifs.is_ptr_capture
                || exprNeedsFullBorrowAnalysis(cg, ifs.cond)
                || stmtNeedsFullBorrowAnalysis(cg, ifs.cons)
                || (ifs.alt != NO_NODE && stmtNeedsFullBorrowAnalysis(cg, ifs.alt));
        },
        .While => |wid| {
            const ws = cg.pool.getWhileStmt(wid);
            return ws.is_ptr_capture
                || exprNeedsFullBorrowAnalysis(cg, ws.cond)
                || (ws.continue_expr != NO_NODE && exprNeedsFullBorrowAnalysis(cg, ws.continue_expr))
                || stmtNeedsFullBorrowAnalysis(cg, ws.body);
        },
        .For => |fid| {
            const fs = cg.pool.getForStmt(fid);
            if (fs.mode != IterMode.Borrow || fs.raw_header != null) return true;
            if (fs.expr == NO_NODE) return true;
            const is_range = switch (cg.pool.getExpr(fs.expr)) {
                .Range => true,
                else => false,
            };
            if (!is_range) return true;
            return exprNeedsFullBorrowAnalysis(cg, fs.expr)
                || stmtNeedsFullBorrowAnalysis(cg, fs.body);
        },
        .Match => |mid| {
            const m = cg.pool.getMatchExpr(mid);
            if (exprNeedsFullBorrowAnalysis(cg, m.disc)) return true;
            const aids = cg.pool.getIdSlice(m.arms);
            let i: usize = 0;
            while (i < aids.len) : (i += 1) {
                const arm = cg.pool.getMatchArm(aids[i]);
                if (arm.is_capture_ptr
                    || (arm.guard != NO_NODE && exprNeedsFullBorrowAnalysis(cg, arm.guard))
                    || stmtNeedsFullBorrowAnalysis(cg, arm.body))
                {
                    return true;
                }
            }
            return false;
        },
        .Spawn, .Func, .Fuzz => return true,
        .Defer => |s| return stmtNeedsFullBorrowAnalysis(cg, s),
        .ErrDefer => |s| return stmtNeedsFullBorrowAnalysis(cg, s),
        .Block => |b| return stmtsNeedFullBorrowAnalysis(cg, b.body),
        .ComptimeBlock => |b| return stmtsNeedFullBorrowAnalysis(cg, b.body),
        .UnsafeBlock => |b| return stmtsNeedFullBorrowAnalysis(cg, b.body),
        .ArenaBlock => |b| return stmtsNeedFullBorrowAnalysis(cg, b.body),
        .TryCatch => |tcid| {
            const tc = cg.pool.getTryCatch(tcid);
            return stmtsNeedFullBorrowAnalysis(cg, tc.try_block.body)
                || (tc.catch_body != NO_NODE && stmtNeedsFullBorrowAnalysis(cg, tc.catch_body));
        },
    }
}

fn exprNeedsFullBorrowAnalysis(cg: *Codegen, eid: ExprId): bool {
    if (eid == NO_NODE) return false;
    switch (cg.pool.getExpr(eid)) {
        .Borrow, .Slice, .Deref, .Move, .Spawn, .Await, .Receive,
        .BoxNew, .Downcast, .Arrow, .Zig, .Array, .ArrayRepeat,
        .Dict, .ComptimeMap => return true,
        .Ident, .Lit, .PipePlaceholder, .Continue,
        .LabeledContinue, .InlineAsm => return false,
        .ReflectType => |ts| return typeContainsBorrowOrRef(cg, ts.target_ty),
        .TypeVal => |ts| return typeContainsBorrowOrRef(cg, ts.target_ty),
        .ReflectOf => |es| return exprNeedsFullBorrowAnalysis(cg, es.expr),
        .Question => |e| return exprNeedsFullBorrowAnalysis(cg, e),
        .ErrWrap => |e| return exprNeedsFullBorrowAnalysis(cg, e),
        .Unwrap => |e| return exprNeedsFullBorrowAnalysis(cg, e),
        .BitNot => |e| return exprNeedsFullBorrowAnalysis(cg, e),
        .Neg => |e| return exprNeedsFullBorrowAnalysis(cg, e),
        .ComptimeExpr => |e| return exprNeedsFullBorrowAnalysis(cg, e),
        .Cast => |c| return typeContainsBorrowOrRef(cg, c.target_ty) || exprNeedsFullBorrowAnalysis(cg, c.expr),
        .Bin => |b0| {
            let cur_id = eid;
            while (cur_id != NO_NODE) {
                switch (cg.pool.getExpr(cur_id)) {
                    .Bin => |b| {
                        if (exprNeedsFullBorrowAnalysis(cg, b.right)) return true;
                        cur_id = b.left;
                    },
                    else => return exprNeedsFullBorrowAnalysis(cg, cur_id),
                }
            }
            * = b0;
            return false;
        },
        .Call => |c| return callNeedsFullBorrow(cg, c.callee, c.args),
        .New => |c| return callNeedsFullBorrow(cg, c.callee, c.args),
        .OptCall => |c| return callNeedsFullBorrow(cg, c.callee, c.args),
        .Member => |mid| return exprNeedsFullBorrowAnalysis(cg, cg.pool.getMemberExpr(mid).obj),
        .OptMember => |mid| return exprNeedsFullBorrowAnalysis(cg, cg.pool.getMemberExpr(mid).obj),
        .Index => |idx| return exprNeedsFullBorrowAnalysis(cg, idx.obj) || exprNeedsFullBorrowAnalysis(cg, idx.index),
        .Match => |mid| {
            const m = cg.pool.getMatchExpr(mid);
            if (exprNeedsFullBorrowAnalysis(cg, m.disc)) return true;
            const aids = cg.pool.getIdSlice(m.arms);
            let i: usize = 0;
            while (i < aids.len) : (i += 1) {
                const arm = cg.pool.getMatchArm(aids[i]);
                if (arm.is_capture_ptr
                    || (arm.guard != NO_NODE && exprNeedsFullBorrowAnalysis(cg, arm.guard))
                    || stmtNeedsFullBorrowAnalysis(cg, arm.body))
                {
                    return true;
                }
            }
            return false;
        },
        .QuestionFallback => |qf| return exprNeedsFullBorrowAnalysis(cg, qf.expr) || exprNeedsFullBorrowAnalysis(cg, qf.fallback),
        .NullCoalesce => |nc| return exprNeedsFullBorrowAnalysis(cg, nc.left) || exprNeedsFullBorrowAnalysis(cg, nc.right),
        .Catch => |cid| {
            const ce = cg.pool.getCatchExpr(cid);
            return exprNeedsFullBorrowAnalysis(cg, ce.expr) || stmtNeedsFullBorrowAnalysis(cg, ce.body);
        },
        .Object => |fids_r| {
            const fids = cg.pool.getIdSlice(fids_r);
            let i: usize = 0;
            while (i < fids.len) : (i += 1) {
                if (exprNeedsFullBorrowAnalysis(cg, cg.pool.getObjectField(fids[i]).val)) return true;
            }
            return false;
        },
        .EnumInit => |eiid| {
            const ei = cg.pool.getEnumInit(eiid);
            if (fr := ei.fields) {
                const fids = cg.pool.getIdSlice(fr);
                let i: usize = 0;
                while (i < fids.len) : (i += 1) {
                    if (exprNeedsFullBorrowAnalysis(cg, cg.pool.getEnumInitField(fids[i]).val)) return true;
                }
            }
            if (tr := ei.tuple_args) {
                const aids = cg.pool.getIdSlice(tr);
                let i: usize = 0;
                while (i < aids.len) : (i += 1) {
                    if (exprNeedsFullBorrowAnalysis(cg, aids[i])) return true;
                }
            }
            return false;
        },
        .Template => |tid| {
            const eids = cg.pool.getIdSlice(cg.pool.getTemplate(tid).expressions);
            let i: usize = 0;
            while (i < eids.len) : (i += 1) {
                if (exprNeedsFullBorrowAnalysis(cg, eids[i])) return true;
            }
            return false;
        },
        .Builtin => |b| {
            const aids = cg.pool.getIdSlice(b.args);
            let i: usize = 0;
            while (i < aids.len) : (i += 1) {
                if (exprNeedsFullBorrowAnalysis(cg, aids[i])) return true;
            }
            return false;
        },
        .Range => |r| return exprNeedsFullBorrowAnalysis(cg, r.start) || exprNeedsFullBorrowAnalysis(cg, r.end),
        .Unsafe => |b| return stmtsNeedFullBorrowAnalysis(cg, b.body),
        .Comptime => |b| return stmtsNeedFullBorrowAnalysis(cg, b.body),
        .Arena => |b| return stmtsNeedFullBorrowAnalysis(cg, b.body),
        .LabeledBlock => |lbid| return stmtsNeedFullBorrowAnalysis(cg, cg.pool.getLabeledBlock(lbid).block.body),
        .If => |ifid| {
            const i = cg.pool.getIfExpr(ifid);
            return i.is_ptr_capture
                || exprNeedsFullBorrowAnalysis(cg, i.cond)
                || exprNeedsFullBorrowAnalysis(cg, i.cons)
                || (i.alt != NO_NODE && exprNeedsFullBorrowAnalysis(cg, i.alt));
        },
        .While => |we| {
            const ws = cg.pool.getWhileStmt(we.stmt);
            return ws.is_ptr_capture
                || exprNeedsFullBorrowAnalysis(cg, ws.cond)
                || (ws.continue_expr != NO_NODE && exprNeedsFullBorrowAnalysis(cg, ws.continue_expr))
                || stmtNeedsFullBorrowAnalysis(cg, ws.body)
                || (we.else_expr != NO_NODE && exprNeedsFullBorrowAnalysis(cg, we.else_expr));
        },
        .Break => |sp| return sp.value != NO_NODE && exprNeedsFullBorrowAnalysis(cg, sp.value),
        .LabeledBreak => |lbid| {
            const lb = cg.pool.getLabeledBreak(lbid);
            return lb.value != NO_NODE && exprNeedsFullBorrowAnalysis(cg, lb.value);
        },
        .Return => |sp| return sp.value != NO_NODE && exprNeedsFullBorrowAnalysis(cg, sp.value),
    }
}

fn callNeedsFullBorrow(cg: *Codegen, callee: ExprId, args_r: IdRange): bool {
    if (exprNeedsFullBorrowAnalysis(cg, callee)) return true;
    const aids = cg.pool.getIdSlice(args_r);
    let i: usize = 0;
    while (i < aids.len) : (i += 1) {
        if (exprNeedsFullBorrowAnalysis(cg, aids[i])) return true;
    }
    return false;
}

// ============================================================================
// Fast-Path Used-Identifier Collector & NLL Last-Use Computation
// ============================================================================

fn blockNeedsFastIdentCheck(cg: *Codegen, range: IdRange): bool {
    const sids = cg.pool.getIdSlice(range);
    let i: usize = 0;
    while (i < sids.len) : (i += 1) {
        if (stmtNeedsFastIdentCheck(cg, sids[i])) return true;
    }
    return false;
}

fn stmtNeedsFastIdentCheck(cg: *Codegen, sid: StmtId): bool {
    if (sid == NO_NODE) return false;
    switch (cg.pool.getStmt(sid)) {
        .Var => |vid| return cg.pool.getVarDecl(vid).kind == .Const,
        .While => |wid| {
            const ws = cg.pool.getWhileStmt(wid);
            return ws.capture != null || stmtNeedsFastIdentCheck(cg, ws.body);
        },
        .If => |iid| {
            const ifs = cg.pool.getIfStmt(iid);
            return stmtNeedsFastIdentCheck(cg, ifs.cons)
                || (ifs.alt != NO_NODE && stmtNeedsFastIdentCheck(cg, ifs.alt));
        },
        .For => |fid| return stmtNeedsFastIdentCheck(cg, cg.pool.getForStmt(fid).body),
        .Match => |mid| {
            const aids = cg.pool.getIdSlice(cg.pool.getMatchExpr(mid).arms);
            let i: usize = 0;
            while (i < aids.len) : (i += 1) {
                if (stmtNeedsFastIdentCheck(cg, cg.pool.getMatchArm(aids[i]).body)) return true;
            }
            return false;
        },
        .Block => |b| return blockNeedsFastIdentCheck(cg, b.body),
        .UnsafeBlock => |b| return blockNeedsFastIdentCheck(cg, b.body),
        .ArenaBlock => |b| return blockNeedsFastIdentCheck(cg, b.body),
        .ComptimeBlock => |b| return blockNeedsFastIdentCheck(cg, b.body),
        .TryCatch => |tcid| {
            const tc = cg.pool.getTryCatch(tcid);
            return blockNeedsFastIdentCheck(cg, tc.try_block.body)
                || (tc.catch_body != NO_NODE && stmtNeedsFastIdentCheck(cg, tc.catch_body));
        },
        .Defer => |s| return stmtNeedsFastIdentCheck(cg, s),
        .ErrDefer => |s| return stmtNeedsFastIdentCheck(cg, s),
        else => return false,
    }
}

pub fn collectFastUsedIdentsIfNeeded(cg: *Codegen, block: BlockStmt): RaiiColError!void {
    if (!blockNeedsFastIdentCheck(cg, block.body)) return;
    let refs = ManagedStringMap<bool>.init(cg.alloc);
    collectFastUsedIdentsRange(cg, block.body, &refs)?;
    let i: usize = 0;
    while (i < refs.slotCount()) : (i += 1) {
        if (refs.isOccupied(i)) {
            cg.fast_used_idents.put(refs.keyAt(i), 1)?;
        }
    }
}

fn collectFastUsedIdentsRange(
    cg: *Codegen,
    range: IdRange,
    out: *ManagedStringMap<bool>,
): RaiiColError!void {
    const sids = cg.pool.getIdSlice(range);
    let i: usize = 0;
    while (i < sids.len) : (i += 1) {
        collectFastUsedIdentsStmt(cg, sids[i], out)?;
    }
}

fn collectFastUsedIdentsStmt(
    cg: *Codegen,
    sid: StmtId,
    out: *ManagedStringMap<bool>,
): RaiiColError!void {
    if (sid == NO_NODE) return;
    switch (cg.pool.getStmt(sid)) {
        .Var => |vid| {
            const v = cg.pool.getVarDecl(vid);
            if (v.init_expr != NO_NODE) findReferencedVarsInExpr(cg.pool, cg.source, v.init_expr, out)?;
        },
        .Expr => |eid| {
            if (eid == NO_NODE) return;
            switch (cg.pool.getExpr(eid)) {
                .Bin => |b| {
                    if (b.op == BinaryOp.Assign) {
                        findReferencedVarsInExpr(cg.pool, cg.source, b.right, out)?;
                        if (b.left != NO_NODE) {
                            switch (cg.pool.getExpr(b.left)) {
                                .Member => |mid| findReferencedVarsInExpr(cg.pool, cg.source, cg.pool.getMemberExpr(mid).obj, out)?,
                                .Index => |idx| {
                                    findReferencedVarsInExpr(cg.pool, cg.source, idx.obj, out)?;
                                    findReferencedVarsInExpr(cg.pool, cg.source, idx.index, out)?;
                                },
                                else => {},
                            }
                        }
                        return;
                    }
                },
                else => {},
            }
            findReferencedVarsInExpr(cg.pool, cg.source, eid, out)?;
        },
        .Return => |r| {
            if (r.arg != NO_NODE) findReferencedVarsInExpr(cg.pool, cg.source, r.arg, out)?;
        },
        .Block => |b| collectFastUsedIdentsRange(cg, b.body, out)?,
        .UnsafeBlock => |b| collectFastUsedIdentsRange(cg, b.body, out)?,
        .ArenaBlock => |b| collectFastUsedIdentsRange(cg, b.body, out)?,
        .ComptimeBlock => |b| collectFastUsedIdentsRange(cg, b.body, out)?,
        .If => |iid| {
            const ifs = cg.pool.getIfStmt(iid);
            findReferencedVarsInExpr(cg.pool, cg.source, ifs.cond, out)?;
            collectFastUsedIdentsStmt(cg, ifs.cons, out)?;
            if (ifs.alt != NO_NODE) collectFastUsedIdentsStmt(cg, ifs.alt, out)?;
        },
        .While => |wid| {
            const ws = cg.pool.getWhileStmt(wid);
            findReferencedVarsInExpr(cg.pool, cg.source, ws.cond, out)?;
            if (ws.continue_expr != NO_NODE) findReferencedVarsInExpr(cg.pool, cg.source, ws.continue_expr, out)?;
            collectFastUsedIdentsStmt(cg, ws.body, out)?;
        },
        .For => |fid| {
            const fs = cg.pool.getForStmt(fid);
            findReferencedVarsInExpr(cg.pool, cg.source, fs.expr, out)?;
            collectFastUsedIdentsStmt(cg, fs.body, out)?;
        },
        .Match => |mid| {
            const m = cg.pool.getMatchExpr(mid);
            findReferencedVarsInExpr(cg.pool, cg.source, m.disc, out)?;
            const aids = cg.pool.getIdSlice(m.arms);
            let i: usize = 0;
            while (i < aids.len) : (i += 1) {
                const arm = cg.pool.getMatchArm(aids[i]);
                if (arm.guard != NO_NODE) findReferencedVarsInExpr(cg.pool, cg.source, arm.guard, out)?;
                collectFastUsedIdentsStmt(cg, arm.body, out)?;
            }
        },
        .TryCatch => |tcid| {
            const tc = cg.pool.getTryCatch(tcid);
            collectFastUsedIdentsRange(cg, tc.try_block.body, out)?;
            if (tc.catch_body != NO_NODE) collectFastUsedIdentsStmt(cg, tc.catch_body, out)?;
        },
        .Defer => |s| collectFastUsedIdentsStmt(cg, s, out)?,
        .ErrDefer => |s| collectFastUsedIdentsStmt(cg, s, out)?,
        else => {},
    }
}

pub fn computeLastUsesBlock(cg: *Codegen, block: BlockStmt, counter: *usize): RaiiColError!void {
    const sids = cg.pool.getIdSlice(block.body);
    let i: usize = 0;
    while (i < sids.len) : (i += 1) {
        computeLastUsesStmt(cg, sids[i], counter)?;
    }
}

fn recordRefsAtIdx(cg: *Codegen, refs: *ManagedStringMap<bool>, idx: usize): RaiiColError!void {
    let i: usize = 0;
    while (i < refs.slotCount()) : (i += 1) {
        if (refs.isOccupied(i)) {
            cg.last_use_map.put(refs.keyAt(i), idx)?;
        }
    }
}

pub fn computeLastUsesStmt(cg: *Codegen, sid: StmtId, counter: *usize): RaiiColError!void {
    if (sid == NO_NODE) return;
    counter.* += 1;
    const idx = counter.*;
    let refs = ManagedStringMap<bool>.init(cg.alloc);
    switch (cg.pool.getStmt(sid)) {
        .Var => |vid| {
            const v = cg.pool.getVarDecl(vid);
            if (v.init_expr != NO_NODE) findReferencedVarsInExpr(cg.pool, cg.source, v.init_expr, &refs)?;
            recordRefsAtIdx(cg, &refs, idx)?;
        },
        .Expr => |eid| {
            if (eid != NO_NODE) {
                let handled_assign = false;
                switch (cg.pool.getExpr(eid)) {
                    .Bin => |b| {
                        if (b.op == BinaryOp.Assign) {
                            handled_assign = true;
                            findReferencedVarsInExpr(cg.pool, cg.source, b.right, &refs)?;
                            if (b.left != NO_NODE) {
                                switch (cg.pool.getExpr(b.left)) {
                                    .Member => |mid| findReferencedVarsInExpr(cg.pool, cg.source, cg.pool.getMemberExpr(mid).obj, &refs)?,
                                    .Deref => |inner| findReferencedVarsInExpr(cg.pool, cg.source, inner, &refs)?,
                                    .Index => |ix| {
                                        findReferencedVarsInExpr(cg.pool, cg.source, ix.obj, &refs)?;
                                        findReferencedVarsInExpr(cg.pool, cg.source, ix.index, &refs)?;
                                    },
                                    else => {},
                                }
                            }
                        }
                    },
                    else => {},
                }
                if (!handled_assign) {
                    findReferencedVarsInExpr(cg.pool, cg.source, eid, &refs)?;
                }
                recordRefsAtIdx(cg, &refs, idx)?;
            }
        },
        .Return => |r| {
            if (r.arg != NO_NODE) findReferencedVarsInExpr(cg.pool, cg.source, r.arg, &refs)?;
            recordRefsAtIdx(cg, &refs, idx)?;
        },
        .Break, .Continue => {},
        .Block => |b| computeLastUsesBlock(cg, b, counter)?,
        .UnsafeBlock => |b| computeLastUsesBlock(cg, b, counter)?,
        .ArenaBlock => |b| computeLastUsesBlock(cg, b, counter)?,
        .If => |iid| {
            const ifs = cg.pool.getIfStmt(iid);
            findReferencedVarsInExpr(cg.pool, cg.source, ifs.cond, &refs)?;
            recordRefsAtIdx(cg, &refs, idx)?;
            computeLastUsesStmtOrBlock(cg, ifs.cons, counter)?;
            if (ifs.alt != NO_NODE) computeLastUsesStmtOrBlock(cg, ifs.alt, counter)?;
        },
        .While => |wid| {
            const ws = cg.pool.getWhileStmt(wid);
            findReferencedVarsInExpr(cg.pool, cg.source, ws.cond, &refs)?;
            if (ws.continue_expr != NO_NODE) findReferencedVarsInExpr(cg.pool, cg.source, ws.continue_expr, &refs)?;
            recordRefsAtIdx(cg, &refs, idx)?;
            computeLastUsesStmtOrBlock(cg, ws.body, counter)?;
        },
        .For => |fid| {
            const fs = cg.pool.getForStmt(fid);
            findReferencedVarsInExpr(cg.pool, cg.source, fs.expr, &refs)?;
            recordRefsAtIdx(cg, &refs, idx)?;
            computeLastUsesStmtOrBlock(cg, fs.body, counter)?;
        },
        .Match => |mid| {
            const m = cg.pool.getMatchExpr(mid);
            findReferencedVarsInExpr(cg.pool, cg.source, m.disc, &refs)?;
            recordRefsAtIdx(cg, &refs, idx)?;
            const aids = cg.pool.getIdSlice(m.arms);
            let i: usize = 0;
            while (i < aids.len) : (i += 1) {
                const arm = cg.pool.getMatchArm(aids[i]);
                if (arm.guard != NO_NODE) {
                    let grefs = ManagedStringMap<bool>.init(cg.alloc);
                    findReferencedVarsInExpr(cg.pool, cg.source, arm.guard, &grefs)?;
                    recordRefsAtIdx(cg, &grefs, idx)?;
                }
                computeLastUsesStmtOrBlock(cg, arm.body, counter)?;
            }
        },
        .TryCatch => |tcid| {
            const tc = cg.pool.getTryCatch(tcid);
            computeLastUsesBlock(cg, tc.try_block, counter)?;
            if (tc.catch_body != NO_NODE) computeLastUsesStmtOrBlock(cg, tc.catch_body, counter)?;
        },
        .Defer => |d| computeLastUsesStmt(cg, d, counter)?,
        .ErrDefer => |d| computeLastUsesStmt(cg, d, counter)?,
        else => {},
    }
}

fn computeLastUsesStmtOrBlock(cg: *Codegen, sid: StmtId, counter: *usize): RaiiColError!void {
    if (sid == NO_NODE) return;
    switch (cg.pool.getStmt(sid)) {
        .Block => |b| computeLastUsesBlock(cg, b, counter)?,
        else => computeLastUsesStmt(cg, sid, counter)?,
    }
}
