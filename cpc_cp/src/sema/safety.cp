// cpc_cp/src/sema/safety.cp
// 1:1 lossless port of `cpc/src/sema/safety.rs`:
// Compile-time bounds & negative index verification, raw pointer safety,
// async/coroutine isolation (`spawn`/`send`), null-narrowing extraction,
// NLL block-level borrow conflict checking (E0202), `?` error conversion check (E0220),
// and match/switch exhaustiveness verification (E0221).

import std from "std";
import { OwnedBytes, ManagedVec, ManagedStringMap, RaiiColError } from "cap:col";
import { Span, NO_NODE } from "../span.cp";
import {
    IdRange, ExprId, StmtId, PatternId, MatchExprId, ArrowExprId,
    BlockStmt, BinaryOp, CallExpr, BuiltinCall,
} from "../ast.cp";
import {
    findReferencedVarsInExpr, findReferencedVarsInBlock, findReferencedVarsInStmt,
    getDeclaredVarsInBlock, extractIdentsFromPat,
} from "../ast_visitor.cp";
import { SemaTypeId, NO_SEMA_TYPE, SemaStr, SemaErrorKind, TY_UNKNOWN } from "./types.cp";
import { Analyzer, SymbolKind } from "./state.cp";
import { resolveArraySize, resolveType } from "./coerce.cp";
import { tryInferExprType } from "./type_infer.cp";
import {
    findOwnedRaiiDestructor,
    emitNegativeIndex, emitCompileTimeIndexOutOfBounds,
    emitUnboundedRawPointerMutation, emitUnsafeRequired,
    emitAsyncIsolationViolation,
} from "./safety_raii.cp";

// ============================================================================
// Known-Length Inference & Compile-Time Bounds Checking
// ============================================================================

pub fn inferKnownLength(az: *Analyzer, ty: SemaTypeId, init_expr: ExprId): usize? {
    const curr_ty = az.ty_pool.stripBorrow(ty);
    switch (az.ty_pool.get(curr_ty)) {
        .FixedArray => |fa| return resolveArraySize(az, fa),
        else => {},
    }
    if (init_expr != NO_NODE) {
        switch (az.pool.getExpr(init_expr)) {
            .Lit => |lit| {
                switch (lit) {
                    .Str => |sref| return az.pool.strSlice(az.source, sref).len,
                    else => {},
                }
            },
            .Array => |range| {
                if (range.len == 0 && az.ty_pool.get(curr_ty) != .FixedArray) return null;
                return range.len as usize;
            },
            .ArrayRepeat => |rep| {
                if (n := az.evalIntExpr(rep.count)) {
                    if (n >= 0) return n as usize;
                }
            },
            .Borrow => |b| {
                if (b.expr != NO_NODE) {
                    switch (az.pool.getExpr(b.expr)) {
                        .Ident => |id| {
                            if (len := az.getKnownLength(az.pool.identText(az.source, id))) return len;
                        },
                        .Index => |idx_e| {
                            if (idx_e.obj != NO_NODE) {
                                switch (az.pool.getExpr(idx_e.obj)) {
                                    .Ident => |id| {
                                        if (buf_len := az.getKnownLength(az.pool.identText(az.source, id))) {
                                            if (idx_val := az.evalIntExpr(idx_e.index)) {
                                                if (idx_val >= 0 && (idx_val as usize) <= buf_len) {
                                                    return buf_len - (idx_val as usize);
                                                }
                                            }
                                        }
                                    },
                                    else => {},
                                }
                            }
                        },
                        else => {},
                    }
                }
            },
            .Slice => |sl| {
                if (sl.start != NO_NODE && sl.end != NO_NODE) {
                    if (s_val := az.evalIntExpr(sl.start)) {
                        if (e_val := az.evalIntExpr(sl.end)) {
                            if (e_val >= s_val && s_val >= 0) {
                                return (e_val - s_val) as usize;
                            }
                        }
                    }
                }
            },
            .Ident => |id| {
                if (len := az.getKnownLength(az.pool.identText(az.source, id))) return len;
            },
            else => {},
        }
    }
    return null;
}

pub fn checkIndexExpr(az: *Analyzer, obj: ExprId, index: ExprId, is_write: bool, span: Span): RaiiColError!bool {
    const idx_opt = az.evalIntExpr(index);
    if (idx := idx_opt) {
        if (idx < 0) {
            emitNegativeIndex(az, idx, span)?;
            return false;
        }
    }

    let known_len: usize? = null;
    if (obj != NO_NODE) {
        switch (az.pool.getExpr(obj)) {
            .Ident => |id| { known_len = az.getKnownLength(az.pool.identText(az.source, id)); },
            else => {},
        }
    }
    const obj_ty_opt = tryInferExprType(az, obj)?;
    if (known_len == null) {
        if (oty := obj_ty_opt) {
            const stripped = az.ty_pool.stripBorrow(oty);
            switch (az.ty_pool.get(stripped)) {
                .FixedArray => |fa| { known_len = resolveArraySize(az, fa); },
                else => {},
            }
        }
    }
    if (known_len == null && obj != NO_NODE) {
        switch (az.pool.getExpr(obj)) {
            .Lit => |lit| {
                switch (lit) {
                    .Str => |sref| { known_len = az.pool.strSlice(az.source, sref).len; },
                    else => {},
                }
            },
            else => {},
        }
    }

    if (idx := idx_opt) {
        if (len := known_len) {
            if ((idx as usize) >= len) {
                emitCompileTimeIndexOutOfBounds(az, idx, len, span)?;
                return false;
            }
        }
    }

    if (ty := obj_ty_opt) {
        const base_ty = az.ty_pool.stripBorrow(ty);
        const bt = az.ty_pool.get(base_ty);
        const is_raw_ptr = bt == .ManyRawPtr || bt == .CPtr || bt == .SentinelPtr || bt == .RawPtr;
        let is_cstr_ref = bt == .CStr;
        switch (bt) {
            .Ref => |s| {
                const nm = az.ty_pool.strSlice(s);
                if (std.mem.eql(u8, nm, "cstring") || std.mem.eql(u8, nm, "cstr")) is_cstr_ref = true;
            },
            else => {},
        }
        const is_unbounded = is_raw_ptr || is_cstr_ref;

        if (is_write) {
            if (is_unbounded && !az.isInUnsafe()) {
                let proven_safe = false;
                if (idx := idx_opt) {
                    if (len := known_len) {
                        proven_safe = idx >= 0 && (idx as usize) < len;
                    }
                }
                if (!proven_safe) {
                    let vname: []const u8 = "pointer";
                    if (obj != NO_NODE) {
                        switch (az.pool.getExpr(obj)) {
                            .Ident => |id| { vname = az.pool.identText(az.source, id); },
                            else => {},
                        }
                    }
                    emitUnboundedRawPointerMutation(az, vname, span)?;
                    return false;
                }
            }
        } else if (is_raw_ptr && !az.isInUnsafe()) {
            let vname: []const u8 = "pointer";
            if (obj != NO_NODE) {
                switch (az.pool.getExpr(obj)) {
                    .Ident => |id| { vname = az.pool.identText(az.source, id); },
                    else => {},
                }
            }
            let msg = OwnedBytes.init(az.alloc);
            msg.appendFmt("Indexing raw pointer '{s}' requires an unsafe block or unsafe function", .{vname})?;
            emitUnsafeRequired(az, msg.asSlice(), span)?;
        }
    }
    return true;
}

// ============================================================================
// Concurrency & Async Isolation Checks (E0209, E0305)
// ============================================================================

pub fn isSafeConcurrencyType(az: *Analyzer, ty: SemaTypeId): bool {
    return isSafeConcurrencyDepth(az, ty, 0);
}

fn isSafeConcurrencyDepth(az: *Analyzer, ty: SemaTypeId, depth: u32): bool {
    if (depth > 16) return false;
    switch (az.ty_pool.get(ty)) {
        .U8, .I8, .U16, .I16, .I32, .U32, .I64, .U64, .I128, .U128,
        .ISize, .USize, .F32, .F64, .Bool, .Void, .PID, .String, .Shared => return true,
        .Ref => |s| {
            const name = az.ty_pool.strSlice(s);
            if (std.mem.eql(u8, name, "Shared")
                || std.mem.startsWith(u8, name, "Shared<")
                || std.mem.eql(u8, name, "Atomic")
                || std.mem.startsWith(u8, name, "Atomic<")
                || std.mem.startsWith(u8, name, "std.atomic.")
                || std.mem.eql(u8, name, "std.Thread.Mutex")
                || std.mem.eql(u8, name, "std.Thread.RwLock")
                || std.mem.eql(u8, name, "SharedTensor")
                || std.mem.eql(u8, name, "Mutex")
                || std.mem.startsWith(u8, name, "Mutex<")
                || std.mem.eql(u8, name, "RwLock")
                || std.mem.startsWith(u8, name, "RwLock<")
                || std.mem.eql(u8, name, "PID"))
            {
                return true;
            }
            if (cidx := az.classes.get(name)) {
                const cls = az.class_infos.items[cidx as usize];
                if (cls.is_ref) return false;
                const flds = az.ty_pool.getFieldList(cls.fields);
                let i: usize = 0;
                while (i < flds.len) : (i += 1) {
                    if (!isSafeConcurrencyDepth(az, flds[i].ty, depth + 1)) return false;
                }
                return true;
            }
            return false;
        },
        .Optional => |inner| return isSafeConcurrencyDepth(az, inner, depth + 1),
        .ErrorUnion => |inner| return isSafeConcurrencyDepth(az, inner, depth + 1),
        .ResultType => |rt| return isSafeConcurrencyDepth(az, rt.ok_ty, depth + 1),
        .Tuple => |tr| {
            const elems = az.ty_pool.getTypeList(tr);
            let i: usize = 0;
            while (i < elems.len) : (i += 1) {
                if (!isSafeConcurrencyDepth(az, elems[i], depth + 1)) return false;
            }
            return true;
        },
        .FixedArray => |fa| return isSafeConcurrencyDepth(az, fa.elem, depth + 1),
        else => return false,
    }
}

fn findIdentSpanInExpr(az: *Analyzer, expr_id: ExprId, name: []const u8): Span? {
    if (expr_id == NO_NODE) return null;
    switch (az.pool.getExpr(expr_id)) {
        .Ident => |id| {
            if (std.mem.eql(u8, az.pool.identText(az.source, id), name)) return id.span;
            return null;
        },
        .Bin => |b| {
            if (sp := findIdentSpanInExpr(az, b.left, name)) return sp;
            return findIdentSpanInExpr(az, b.right, name);
        },
        .Deref => |inner| return findIdentSpanInExpr(az, inner, name),
        .Borrow => |b| return findIdentSpanInExpr(az, b.expr, name),
        .Call => |c| {
            if (sp := findIdentSpanInExpr(az, c.callee, name)) return sp;
            const args = az.pool.getIdSlice(c.args);
            let i: usize = 0;
            while (i < args.len) : (i += 1) {
                if (sp := findIdentSpanInExpr(az, args[i], name)) return sp;
            }
            return null;
        },
        .Member => |mid| return findIdentSpanInExpr(az, az.pool.getMemberExpr(mid).obj, name),
        else => return null,
    }
}

fn findIdentSpanInBlock(az: *Analyzer, blk: BlockStmt, name: []const u8): Span? {
    const sids = az.pool.getIdSlice(blk.body);
    let i: usize = 0;
    while (i < sids.len) : (i += 1) {
        switch (az.pool.getStmt(sids[i])) {
            .Expr => |e| { if (sp := findIdentSpanInExpr(az, e, name)) return sp; },
            .Var => |vid| {
                const v = az.pool.getVarDecl(vid);
                if (v.init_expr != NO_NODE) {
                    if (sp := findIdentSpanInExpr(az, v.init_expr, name)) return sp;
                }
            },
            .Block => |b| { if (sp := findIdentSpanInBlock(az, b, name)) return sp; },
            else => {},
        }
    }
    return null;
}

pub fn findIdentSpanInArrow(az: *Analyzer, arrow_id: ArrowExprId, name: []const u8): Span? {
    const arrow = az.pool.getArrowExpr(arrow_id);
    return switch (arrow.body) {
        .Expr => |e| findIdentSpanInExpr(az, e, name),
        .Block => |b| findIdentSpanInBlock(az, b, name),
    };
}

fn collectMovedInExpr(az: *Analyzer, expr_id: ExprId, moved: *ManagedStringMap<u8>): RaiiColError!void {
    if (expr_id == NO_NODE) return;
    switch (az.pool.getExpr(expr_id)) {
        .Move => |inner| {
            if (inner != NO_NODE) {
                switch (az.pool.getExpr(inner)) {
                    .Ident => |id| moved.put(az.pool.identText(az.source, id), 1)?,
                    else => {},
                }
            }
        },
        .Bin => |b| {
            collectMovedInExpr(az, b.left, moved)?;
            collectMovedInExpr(az, b.right, moved)?;
        },
        .Call => |c| {
            collectMovedInExpr(az, c.callee, moved)?;
            const args = az.pool.getIdSlice(c.args);
            let i: usize = 0;
            while (i < args.len) : (i += 1) {
                collectMovedInExpr(az, args[i], moved)?;
            }
        },
        else => {},
    }
}

fn collectMovedInBlock(az: *Analyzer, blk: BlockStmt, moved: *ManagedStringMap<u8>): RaiiColError!void {
    const sids = az.pool.getIdSlice(blk.body);
    let i: usize = 0;
    while (i < sids.len) : (i += 1) {
        switch (az.pool.getStmt(sids[i])) {
            .Expr => |e| collectMovedInExpr(az, e, moved)?,
            .Var => |vid| {
                const v = az.pool.getVarDecl(vid);
                if (v.init_expr != NO_NODE) collectMovedInExpr(az, v.init_expr, moved)?;
            },
            .Block => |b| collectMovedInBlock(az, b, moved)?,
            else => {},
        }
    }
}

pub fn findMovedVarsInArrow(az: *Analyzer, arrow_id: ArrowExprId, moved: *ManagedStringMap<u8>): RaiiColError!void {
    const arrow = az.pool.getArrowExpr(arrow_id);
    switch (arrow.body) {
        .Expr => |e| collectMovedInExpr(az, e, moved)?,
        .Block => |b| collectMovedInBlock(az, b, moved)?,
    }
}

fn scanMutatedExpr(az: *Analyzer, expr_id: ExprId, mutated: *ManagedStringMap<Span>): RaiiColError!void {
    if (expr_id == NO_NODE) return;
    switch (az.pool.getExpr(expr_id)) {
        .Bin => |b| {
            if (b.op == BinaryOp.Assign && b.left != NO_NODE) {
                switch (az.pool.getExpr(b.left)) {
                    .Ident => |id| {
                        const nm = az.pool.identText(az.source, id);
                        if (!mutated.contains(nm)) mutated.put(nm, b.span)?;
                    },
                    else => {},
                }
            }
            scanMutatedExpr(az, b.left, mutated)?;
            scanMutatedExpr(az, b.right, mutated)?;
        },
        .Call => |c| {
            scanMutatedExpr(az, c.callee, mutated)?;
            const args = az.pool.getIdSlice(c.args);
            let i: usize = 0;
            while (i < args.len) : (i += 1) { scanMutatedExpr(az, args[i], mutated)?; }
        },
        .New => |c| {
            scanMutatedExpr(az, c.callee, mutated)?;
            const args = az.pool.getIdSlice(c.args);
            let i: usize = 0;
            while (i < args.len) : (i += 1) { scanMutatedExpr(az, args[i], mutated)?; }
        },
        .OptCall => |c| {
            scanMutatedExpr(az, c.callee, mutated)?;
            const args = az.pool.getIdSlice(c.args);
            let i: usize = 0;
            while (i < args.len) : (i += 1) { scanMutatedExpr(az, args[i], mutated)?; }
        },
        .Member => |mid| scanMutatedExpr(az, az.pool.getMemberExpr(mid).obj, mutated)?,
        .OptMember => |mid| scanMutatedExpr(az, az.pool.getMemberExpr(mid).obj, mutated)?,
        .Index => |idx| {
            scanMutatedExpr(az, idx.obj, mutated)?;
            scanMutatedExpr(az, idx.index, mutated)?;
        },
        .Array => |range| {
            const els = az.pool.getIdSlice(range);
            let i: usize = 0;
            while (i < els.len) : (i += 1) { scanMutatedExpr(az, els[i], mutated)?; }
        },
        .If => |iid| {
            const ie = az.pool.getIfExpr(iid);
            scanMutatedExpr(az, ie.cond, mutated)?;
            scanMutatedExpr(az, ie.cons, mutated)?;
            if (ie.alt != NO_NODE) scanMutatedExpr(az, ie.alt, mutated)?;
        },
        .LabeledBlock => |lbid| scanMutatedBlock(az, az.pool.getLabeledBlock(lbid).block, mutated)?,
        .Unsafe => |b| scanMutatedBlock(az, b, mutated)?,
        .Comptime => |b| scanMutatedBlock(az, b, mutated)?,
        .Arena => |b| scanMutatedBlock(az, b, mutated)?,
        .Match => |mid| {
            const m = az.pool.getMatchExpr(mid);
            scanMutatedExpr(az, m.disc, mutated)?;
            const arms = az.pool.getIdSlice(m.arms);
            let i: usize = 0;
            while (i < arms.len) : (i += 1) {
                scanMutatedStmt(az, az.pool.getMatchArm(arms[i]).body, mutated)?;
            }
        },
        .Await => |e| scanMutatedExpr(az, e, mutated)?,
        .Move => |e| scanMutatedExpr(az, e, mutated)?,
        .Borrow => |b| scanMutatedExpr(az, b.expr, mutated)?,
        .Deref => |e| scanMutatedExpr(az, e, mutated)?,
        .Unwrap => |e| scanMutatedExpr(az, e, mutated)?,
        .Question => |e| scanMutatedExpr(az, e, mutated)?,
        .ErrWrap => |e| scanMutatedExpr(az, e, mutated)?,
        .BoxNew => |e| scanMutatedExpr(az, e, mutated)?,
        .Neg => |e| scanMutatedExpr(az, e, mutated)?,
        .BitNot => |e| scanMutatedExpr(az, e, mutated)?,
        .Builtin => |b| {
            const args = az.pool.getIdSlice(b.args);
            let i: usize = 0;
            while (i < args.len) : (i += 1) { scanMutatedExpr(az, args[i], mutated)?; }
        },
        .Return => |r| { if (r.value != NO_NODE) scanMutatedExpr(az, r.value, mutated)?; },
        .Break => |br| { if (br.value != NO_NODE) scanMutatedExpr(az, br.value, mutated)?; },
        else => {},
    }
}

fn scanMutatedStmt(az: *Analyzer, stmt_id: StmtId, mutated: *ManagedStringMap<Span>): RaiiColError!void {
    if (stmt_id == NO_NODE) return;
    switch (az.pool.getStmt(stmt_id)) {
        .Expr => |e| scanMutatedExpr(az, e, mutated)?,
        .Var => |vid| {
            const v = az.pool.getVarDecl(vid);
            if (v.init_expr != NO_NODE) scanMutatedExpr(az, v.init_expr, mutated)?;
        },
        .Return => |r| { if (r.arg != NO_NODE) scanMutatedExpr(az, r.arg, mutated)?; },
        .Block => |b| scanMutatedBlock(az, b, mutated)?,
        .UnsafeBlock => |b| scanMutatedBlock(az, b, mutated)?,
        .ComptimeBlock => |b| scanMutatedBlock(az, b, mutated)?,
        .ArenaBlock => |b| scanMutatedBlock(az, b, mutated)?,
        .If => |iid| {
            const s = az.pool.getIfStmt(iid);
            scanMutatedExpr(az, s.cond, mutated)?;
            scanMutatedStmt(az, s.cons, mutated)?;
            if (s.alt != NO_NODE) scanMutatedStmt(az, s.alt, mutated)?;
        },
        .While => |wid| {
            const s = az.pool.getWhileStmt(wid);
            scanMutatedExpr(az, s.cond, mutated)?;
            scanMutatedStmt(az, s.body, mutated)?;
        },
        .For => |fid| {
            const s = az.pool.getForStmt(fid);
            scanMutatedExpr(az, s.expr, mutated)?;
            scanMutatedStmt(az, s.body, mutated)?;
        },
        .Match => |mid| {
            const m = az.pool.getMatchExpr(mid);
            scanMutatedExpr(az, m.disc, mutated)?;
            const arms = az.pool.getIdSlice(m.arms);
            let i: usize = 0;
            while (i < arms.len) : (i += 1) {
                scanMutatedStmt(az, az.pool.getMatchArm(arms[i]).body, mutated)?;
            }
        },
        .Defer => |s| scanMutatedStmt(az, s, mutated)?,
        .ErrDefer => |s| scanMutatedStmt(az, s, mutated)?,
        .TryCatch => |tid| {
            const tc = az.pool.getTryCatch(tid);
            scanMutatedBlock(az, tc.try_block, mutated)?;
            if (tc.catch_body != NO_NODE) scanMutatedStmt(az, tc.catch_body, mutated)?;
        },
        else => {},
    }
}

fn scanMutatedBlock(az: *Analyzer, blk: BlockStmt, mutated: *ManagedStringMap<Span>): RaiiColError!void {
    const sids = az.pool.getIdSlice(blk.body);
    let i: usize = 0;
    while (i < sids.len) : (i += 1) {
        scanMutatedStmt(az, sids[i], mutated)?;
    }
}

pub fn findMutatedVarsInArrow(az: *Analyzer, arrow_id: ArrowExprId, mutated: *ManagedStringMap<Span>): RaiiColError!void {
    const arrow = az.pool.getArrowExpr(arrow_id);
    switch (arrow.body) {
        .Expr => |e| scanMutatedExpr(az, e, mutated)?,
        .Block => |b| scanMutatedBlock(az, b, mutated)?,
    }
}

fn isBorrowOrRawPtrType(az: *Analyzer, ty: SemaTypeId): bool {
    const t = az.ty_pool.get(ty);
    return t == .BorrowType || t == .RawPtr || t == .ManyRawPtr || t == .CPtr;
}

pub fn checkAsyncBoundaryArg(az: *Analyzer, arg: ExprId, call_span: Span): RaiiColError!bool {
    * = call_span;
    if (arg == NO_NODE) return true;
    switch (az.pool.getExpr(arg)) {
        .Arrow => |arrow_id| {
            const arrow = az.pool.getArrowExpr(arrow_id);
            let refs = ManagedStringMap<bool>.init(az.alloc);
            let decls = ManagedStringMap<bool>.init(az.alloc);
            switch (arrow.body) {
                .Expr => |e| findReferencedVarsInExpr(az.pool, az.source, e, &refs)?,
                .Block => |b| {
                    findReferencedVarsInBlock(az.pool, az.source, b, &refs)?;
                    let blk_decls = getDeclaredVarsInBlock(az.alloc, az.pool, az.source, b)?;
                    const bsc = blk_decls.slotCount();
                    let bi: usize = 0;
                    while (bi < bsc) : (bi += 1) {
                        if (blk_decls.isOccupied(bi)) decls.put(blk_decls.keyAt(bi), true)?;
                    }
                },
            }
            const dsc = decls.slotCount();
            let di: usize = 0;
            while (di < dsc) : (di += 1) {
                if (decls.isOccupied(di)) * = refs.remove(decls.keyAt(di));
            }
            let inner_params = ManagedStringMap<bool>.init(az.alloc);
            const pids = az.pool.getIdSlice(arrow.params);
            let pi: usize = 0;
            while (pi < pids.len) : (pi += 1) {
                extractIdentsFromPat(az.pool, az.source, pids[pi], &inner_params)?;
            }
            const psc = inner_params.slotCount();
            let pj: usize = 0;
            while (pj < psc) : (pj += 1) {
                if (inner_params.isOccupied(pj)) * = refs.remove(inner_params.keyAt(pj));
            }

            let moved_in_closure = ManagedStringMap<u8>.init(az.alloc);
            findMovedVarsInArrow(az, arrow_id, &moved_in_closure)?;

            let mutated_in_closure = ManagedStringMap<Span>.init(az.alloc);
            findMutatedVarsInArrow(az, arrow_id, &mutated_in_closure)?;
            const msc = mutated_in_closure.slotCount();
            let mi: usize = 0;
            while (mi < msc) : (mi += 1) {
                if (!mutated_in_closure.isOccupied(mi)) continue;
                const vname = mutated_in_closure.keyAt(mi);
                const sp = mutated_in_closure.valueAt(mi);
                if (std.mem.eql(u8, vname, "this")
                    || std.mem.eql(u8, vname, "_")
                    || std.mem.eql(u8, vname, "self")
                    || decls.contains(vname)
                    || inner_params.contains(vname))
                {
                    continue;
                }
                if (sym := az.lookup(vname)) {
                    if (sym == .Var) {
                        let msg = OwnedBytes.init(az.alloc);
                        msg.appendFmt("cannot mutate captured outer variable '{s}' inside concurrent 'spawn' task", .{vname})?;
                        let cause = OwnedBytes.init(az.alloc);
                        cause.appendFmt("concurrent tasks spawned via 'spawn' cannot directly mutate captured outer local variable '{s}', which would cause a data race.", .{vname})?;
                        let sug = OwnedBytes.init(az.alloc);
                        sug.appendFmt("avoid assigning to '{s}' inside 'spawn'; declare a local variable inside the closure or use 'Atomic' / 'Mutex'", .{vname})?;
                        * = az.emitDiag("E0209", msg.asSlice(), sp, cause.asSlice(), "return the computed value from the task and aggregate after 'await join(...)', or wrap shared mutable state in 'Atomic<T>' / 'Mutex<T>'.", sug.asSlice())?;
                        return false;
                    }
                }
            }

            const rsc = refs.slotCount();
            let ri: usize = 0;
            while (ri < rsc) : (ri += 1) {
                if (!refs.isOccupied(ri)) continue;
                const r = refs.keyAt(ri);
                if (std.mem.eql(u8, r, "this") || std.mem.eql(u8, r, "_") || std.mem.eql(u8, r, "self")) continue;
                if (sym := az.lookup(r)) {
                    switch (sym) {
                        .Var => |vs| {
                            if (isBorrowOrRawPtrType(az, vs.ty) || az.local_borrow_vars.contains(r)) {
                                const sp = findIdentSpanInArrow(az, arrow_id, r) orelse arrow.span;
                                emitAsyncIsolationViolation(az, r, sp)?;
                                return false;
                            }
                            if (!isSafeConcurrencyType(az, vs.ty) && !moved_in_closure.contains(r)) {
                                const sp = findIdentSpanInArrow(az, arrow_id, r) orelse arrow.span;
                                emitAsyncIsolationViolation(az, r, sp)?;
                                return false;
                            }
                        },
                        else => {},
                    }
                }
            }
            return true;
        },
        .Move => return true,
        .Borrow => {
            emitAsyncIsolationViolation(az, "", az.pool.exprSpan(arg))?;
            return false;
        },
        .Slice => {
            emitAsyncIsolationViolation(az, "", az.pool.exprSpan(arg))?;
            return false;
        },
        .Lit => |lit| {
            if (lit == .Str) return true;
        },
        .Ident => |id| {
            const name = az.pool.identText(az.source, id);
            if (az.local_borrow_vars.contains(name)) {
                emitAsyncIsolationViolation(az, name, id.span)?;
                return false;
            }
            if (sym := az.lookup(name)) {
                switch (sym) {
                    .Var => |vs| {
                        if (isBorrowOrRawPtrType(az, vs.ty)) {
                            emitAsyncIsolationViolation(az, name, id.span)?;
                            return false;
                        }
                    },
                    else => {},
                }
            }
            return true;
        },
        else => {},
    }

    if (arg_ty := tryInferExprType(az, arg)?) {
        if (isBorrowOrRawPtrType(az, arg_ty)) {
            emitAsyncIsolationViolation(az, "", az.pool.exprSpan(arg))?;
            return false;
        }
    }
    return true;
}

fn isAsyncSendTypeName(raw_name: []const u8): bool {
    let end: usize = raw_name.len;
    let i: usize = 0;
    while (i < raw_name.len) : (i += 1) {
        if (raw_name[i] == '<') {
            end = i;
            break;
        }
    }
    const base_full = raw_name[0..end];
    let start: usize = 0;
    let j: usize = 0;
    while (j < base_full.len) : (j += 1) {
        if (base_full[j] == '.') start = j + 1;
    }
    const name = base_full[start..base_full.len];
    return std.mem.eql(u8, name, "PID")
        || std.mem.eql(u8, name, "Channel")
        || std.mem.eql(u8, name, "LockfreeChannel")
        || std.mem.eql(u8, name, "MpscChannel")
        || std.mem.eql(u8, name, "SpscChannel")
        || std.mem.eql(u8, name, "MpmcChannel")
        || std.mem.eql(u8, name, "BoundedChannel")
        || std.mem.eql(u8, name, "UnboundedChannel")
        || std.mem.eql(u8, name, "AsyncChannel")
        || std.mem.eql(u8, name, "Sender")
        || std.mem.eql(u8, name, "ChannelSender")
        || std.mem.eql(u8, name, "SyncSender")
        || std.mem.eql(u8, name, "AsyncSender")
        || std.mem.eql(u8, name, "Actor")
        || std.mem.eql(u8, name, "ActorRef")
        || std.mem.eql(u8, name, "Mailbox");
}

fn isAsyncSendReceiverType(az: *Analyzer, ty: SemaTypeId): bool {
    let curr = ty;
    let depth: u32 = 0;
    while (depth < 16) : (depth += 1) {
        curr = resolveType(az, curr);
        switch (az.ty_pool.get(curr)) {
            .PID => return true,
            .BorrowType => |bt| curr = bt.inner,
            .RawPtr => |rp| curr = rp.inner,
            .Optional => |inner| curr = inner,
            .ErrorUnion => |inner| curr = inner,
            .Shared => |inner| curr = inner,
            .Aligned => |al| curr = al.inner,
            .Ref => |s| return isAsyncSendTypeName(az.ty_pool.strSlice(s)),
            .GenericInstance => |gi| return isAsyncSendTypeName(az.ty_pool.strSlice(gi.name)),
            else => return false,
        }
    }
    return false;
}

pub fn checkAsyncIsolationForCall(az: *Analyzer, call: CallExpr): RaiiColError!bool {
    if (call.callee == NO_NODE) return true;
    let is_spawn = false;
    let is_send = false;
    let is_method_send = false;
    let method_send_obj: ExprId = NO_NODE;
    switch (az.pool.getExpr(call.callee)) {
        .Ident => |id| {
            const nm = az.pool.identText(az.source, id);
            if (std.mem.eql(u8, nm, "spawn")
                || std.mem.eql(u8, nm, "@task_spawn")
                || std.mem.eql(u8, nm, "@task_spawn_cpu")
                || std.mem.eql(u8, nm, "@worker_spawn"))
            {
                is_spawn = true;
            } else if (std.mem.eql(u8, nm, "send")) {
                is_send = true;
            }
        },
        .Member => |mid| {
            const mem = az.pool.getMemberExpr(mid);
            const pname = az.pool.identText(az.source, mem.prop);
            if (std.mem.eql(u8, pname, "cpu") && mem.obj != NO_NODE) {
                switch (az.pool.getExpr(mem.obj)) {
                    .Ident => |oid| {
                        if (std.mem.eql(u8, az.pool.identText(az.source, oid), "spawn")) is_spawn = true;
                    },
                    else => {},
                }
            } else if (std.mem.eql(u8, pname, "send")) {
                is_method_send = true;
                method_send_obj = mem.obj;
            }
        },
        else => {},
    }

    const args = az.pool.getIdSlice(call.args);
    if (is_spawn) {
        let i: usize = 0;
        while (i < args.len) : (i += 1) {
            if (!checkAsyncBoundaryArg(az, args[i], call.span)?) return false;
        }
    } else if (is_send && args.len >= 2) {
        if (!checkAsyncBoundaryArg(az, args[1], call.span)?) return false;
    } else if (is_method_send && args.len == 1 && method_send_obj != NO_NODE) {
        if (recv_ty := tryInferExprType(az, method_send_obj)?) {
            if (isAsyncSendReceiverType(az, recv_ty)) {
                if (!checkAsyncBoundaryArg(az, args[0], call.span)?) return false;
            }
        }
    }
    return true;
}

pub fn checkAsyncIsolationForBuiltin(az: *Analyzer, call: BuiltinCall): RaiiColError!bool {
    const bname = az.pool.strSlice(az.source, call.name);
    const args = az.pool.getIdSlice(call.args);
    if (std.mem.eql(u8, bname, "@spawn")
        || std.mem.eql(u8, bname, "@task_spawn")
        || std.mem.eql(u8, bname, "@task_spawn_cpu")
        || std.mem.eql(u8, bname, "@worker_spawn"))
    {
        let i: usize = 0;
        while (i < args.len) : (i += 1) {
            if (!checkAsyncBoundaryArg(az, args[i], call.span)?) return false;
        }
    } else if (std.mem.eql(u8, bname, "@send") && args.len >= 2) {
        if (!checkAsyncBoundaryArg(az, args[1], call.span)?) return false;
    }
    return true;
}

// ============================================================================
// Null-Narrowing Extraction, Container / Uninit / Divergence Helpers
// ============================================================================

fn isNullExpr(az: *Analyzer, expr_id: ExprId): bool {
    if (expr_id == NO_NODE) return false;
    switch (az.pool.getExpr(expr_id)) {
        .Lit => |lit| return lit == .Null,
        .Ident => |id| return std.mem.eql(u8, az.pool.identText(az.source, id), "null"),
        else => return false,
    }
}

pub fn extractNotNullVars(az: *Analyzer, expr_id: ExprId, out: *ManagedVec<SemaStr>): RaiiColError!void {
    if (expr_id == NO_NODE) return;
    switch (az.pool.getExpr(expr_id)) {
        .Bin => |bin| {
            if (bin.op == BinaryOp.NotEq) {
                if (isNullExpr(az, bin.right) && bin.left != NO_NODE) {
                    switch (az.pool.getExpr(bin.left)) {
                        .Ident => |id| {
                            const nm = az.pool.identText(az.source, id);
                            if (!std.mem.eql(u8, nm, "null") && !std.mem.eql(u8, nm, "undefined")) {
                                out.push(az.ty_pool.internStr(nm)?)?;
                            }
                        },
                        else => {},
                    }
                } else if (isNullExpr(az, bin.left) && bin.right != NO_NODE) {
                    switch (az.pool.getExpr(bin.right)) {
                        .Ident => |id| {
                            const nm = az.pool.identText(az.source, id);
                            if (!std.mem.eql(u8, nm, "null") && !std.mem.eql(u8, nm, "undefined")) {
                                out.push(az.ty_pool.internStr(nm)?)?;
                            }
                        },
                        else => {},
                    }
                }
            } else if (bin.op == BinaryOp.LogicalAnd) {
                extractNotNullVars(az, bin.left, out)?;
                extractNotNullVars(az, bin.right, out)?;
            }
        },
        .Builtin => |b| {
            if (std.mem.eql(u8, az.pool.strSlice(az.source, b.name), "@not")) {
                const args = az.pool.getIdSlice(b.args);
                if (args.len == 1) extractIsNullVars(az, args[0], out)?;
            }
        },
        else => {},
    }
}

pub fn extractIsNullVars(az: *Analyzer, expr_id: ExprId, out: *ManagedVec<SemaStr>): RaiiColError!void {
    if (expr_id == NO_NODE) return;
    switch (az.pool.getExpr(expr_id)) {
        .Bin => |bin| {
            if (bin.op == BinaryOp.Eq) {
                if (isNullExpr(az, bin.right) && bin.left != NO_NODE) {
                    switch (az.pool.getExpr(bin.left)) {
                        .Ident => |id| {
                            const nm = az.pool.identText(az.source, id);
                            if (!std.mem.eql(u8, nm, "null") && !std.mem.eql(u8, nm, "undefined")) {
                                out.push(az.ty_pool.internStr(nm)?)?;
                            }
                        },
                        else => {},
                    }
                } else if (isNullExpr(az, bin.left) && bin.right != NO_NODE) {
                    switch (az.pool.getExpr(bin.right)) {
                        .Ident => |id| {
                            const nm = az.pool.identText(az.source, id);
                            if (!std.mem.eql(u8, nm, "null") && !std.mem.eql(u8, nm, "undefined")) {
                                out.push(az.ty_pool.internStr(nm)?)?;
                            }
                        },
                        else => {},
                    }
                }
            } else if (bin.op == BinaryOp.LogicalOr) {
                extractIsNullVars(az, bin.left, out)?;
                extractIsNullVars(az, bin.right, out)?;
            }
        },
        .Builtin => |b| {
            if (std.mem.eql(u8, az.pool.strSlice(az.source, b.name), "@not")) {
                const args = az.pool.getIdSlice(b.args);
                if (args.len == 1) extractNotNullVars(az, args[0], out)?;
            }
        },
        else => {},
    }
}

pub fn isMutatingContainerMethod(name: []const u8): bool {
    return std.mem.eql(u8, name, "push")
        || std.mem.eql(u8, name, "push_back")
        || std.mem.eql(u8, name, "push_front")
        || std.mem.eql(u8, name, "clear")
        || std.mem.eql(u8, name, "delete")
        || std.mem.eql(u8, name, "pop")
        || std.mem.eql(u8, name, "pop_back")
        || std.mem.eql(u8, name, "pop_front")
        || std.mem.eql(u8, name, "set")
        || std.mem.eql(u8, name, "put_all")
        || std.mem.eql(u8, name, "add")
        || std.mem.eql(u8, name, "insert")
        || std.mem.eql(u8, name, "remove");
}

pub fn isContainerType(az: *Analyzer, ty: SemaTypeId): bool {
    switch (az.ty_pool.get(ty)) {
        .Slice, .FixedArray, .Tuple, .Map, .Dict, .Set => return true,
        .Ref => |s| {
            const raw = az.ty_pool.strSlice(s);
            const base = if (lt := std.mem.indexOfScalar(u8, raw, '<')) raw[0..lt] else raw;
            return std.mem.eql(u8, base, "Map")
                || std.mem.eql(u8, base, "Set")
                || std.mem.eql(u8, base, "Dict")
                || std.mem.eql(u8, base, "Array")
                || std.mem.eql(u8, base, "CpVec")
                || std.mem.eql(u8, base, "ManagedVec")
                || std.mem.eql(u8, base, "Vec")
                || std.mem.eql(u8, base, "List");
        },
        else => return false,
    }
}

pub fn isScalarUninitTrackable(az: *Analyzer, ty: SemaTypeId): bool {
    switch (az.ty_pool.get(ty)) {
        .U8, .I8, .U16, .I16, .I32, .U32, .I64, .U64, .I128, .U128,
        .ISize, .USize, .F32, .F64, .Bool, .String => return true,
        else => return false,
    }
}

pub fn stmtDiverges(az: *Analyzer, stmt_id: StmtId): bool {
    if (stmt_id == NO_NODE) return false;
    switch (az.pool.getStmt(stmt_id)) {
        .Return, .Break, .Continue => return true,
        .Block => |b| {
            const sids = az.pool.getIdSlice(b.body);
            if (sids.len == 0) return false;
            return stmtDiverges(az, sids[sids.len - 1]);
        },
        .If => |iid| {
            const s = az.pool.getIfStmt(iid);
            if (s.alt == NO_NODE) return false;
            return stmtDiverges(az, s.cons) && stmtDiverges(az, s.alt);
        },
        else => return false,
    }
}

// ============================================================================
// Block-Level NLL Borrow Conflict Checker (E0202)
// ============================================================================

struct MutCallRecord {
    pub owner: SemaStr = SemaStr.empty(),
    pub method: SemaStr = SemaStr.empty(),
    pub span: Span = Span.empty(),
}

fn collectContainerMutCallsInExpr(az: *Analyzer, expr_id: ExprId, out: *ManagedVec<MutCallRecord>): RaiiColError!void {
    if (expr_id == NO_NODE) return;
    switch (az.pool.getExpr(expr_id)) {
        .Call => |call| collectContainerMutCallsInCall(az, call, out)?,
        .OptCall => |call| collectContainerMutCallsInCall(az, call, out)?,
        .Bin => |b| {
            collectContainerMutCallsInExpr(az, b.left, out)?;
            collectContainerMutCallsInExpr(az, b.right, out)?;
        },
        .Await => |e| collectContainerMutCallsInExpr(az, e, out)?,
        .Question => |e| collectContainerMutCallsInExpr(az, e, out)?,
        .Unwrap => |e| collectContainerMutCallsInExpr(az, e, out)?,
        else => {},
    }
}

fn collectContainerMutCallsInCall(az: *Analyzer, call: CallExpr, out: *ManagedVec<MutCallRecord>): RaiiColError!void {
    if (call.callee != NO_NODE) {
        switch (az.pool.getExpr(call.callee)) {
            .Member => |mid| {
                const mem = az.pool.getMemberExpr(mid);
                if (mem.obj != NO_NODE) {
                    switch (az.pool.getExpr(mem.obj)) {
                        .Ident => |oid| {
                            const pname = az.pool.identText(az.source, mem.prop);
                            if (isMutatingContainerMethod(pname)) {
                                out.push(MutCallRecord{
                                    owner: az.ty_pool.internStr(az.pool.identText(az.source, oid))?,
                                    method: az.ty_pool.internStr(pname)?,
                                    span: mem.prop.span,
                                })?;
                            }
                        },
                        else => {},
                    }
                }
            },
            else => {},
        }
        collectContainerMutCallsInExpr(az, call.callee, out)?;
    }
    const args = az.pool.getIdSlice(call.args);
    let i: usize = 0;
    while (i < args.len) : (i += 1) {
        collectContainerMutCallsInExpr(az, args[i], out)?;
    }
}

fn collectContainerMutCallsInStmt(az: *Analyzer, stmt_id: StmtId, out: *ManagedVec<MutCallRecord>): RaiiColError!void {
    if (stmt_id == NO_NODE) return;
    switch (az.pool.getStmt(stmt_id)) {
        .Expr => |e| collectContainerMutCallsInExpr(az, e, out)?,
        .Var => |vid| {
            const v = az.pool.getVarDecl(vid);
            if (v.init_expr != NO_NODE) collectContainerMutCallsInExpr(az, v.init_expr, out)?;
        },
        .Return => |r| { if (r.arg != NO_NODE) collectContainerMutCallsInExpr(az, r.arg, out)?; },
        else => {},
    }
}

fn findLiveBorrowOf(
    az: *Analyzer,
    active_borrows: &ManagedStringMap<SemaStr>,
    later_refs: &ManagedStringMap<bool>,
    owner_name: []const u8,
): ([]const u8)? {
    const sc = active_borrows.slotCount();
    let i: usize = 0;
    while (i < sc) : (i += 1) {
        if (!active_borrows.isOccupied(i)) continue;
        const bname = active_borrows.keyAt(i);
        const oname = az.ty_pool.strSlice(active_borrows.valueAt(i));
        if (std.mem.eql(u8, oname, owner_name) && later_refs.contains(bname)) {
            return bname;
        }
    }
    return null;
}

pub fn checkBlockNllBorrows(az: *Analyzer, stmts_range: IdRange): RaiiColError!void {
    const count = stmts_range.len as usize;
    if (count == 0) return;
    let active_borrows = ManagedStringMap<SemaStr>.init(az.alloc);

    let i: usize = 0;
    while (i < count) : (i += 1) {
        const stmt_id = az.pool.extra_ids.items[(stmts_range.start as usize) + i];

        let later_refs = ManagedStringMap<bool>.init(az.alloc);
        if (!active_borrows.isEmpty() && i + 1 < count) {
            let j: usize = i + 1;
            while (j < count) : (j += 1) {
                const later_sid = az.pool.extra_ids.items[(stmts_range.start as usize) + j];
                findReferencedVarsInStmt(az.pool, az.source, later_sid, &later_refs)?;
            }
        }

        if (!active_borrows.isEmpty() && !later_refs.isEmpty()) {
            // 1. Check mutating container method call on an owner with a live borrow
            let mut_calls = ManagedVec<MutCallRecord>.init(az.alloc);
            collectContainerMutCallsInStmt(az, stmt_id, &mut_calls)?;
            let mi: usize = 0;
            while (mi < mut_calls.len) : (mi += 1) {
                const rec = mut_calls.items[mi];
                const owner_name = az.ty_pool.strSlice(rec.owner);
                if (borrow_name := findLiveBorrowOf(az, &active_borrows, &later_refs, owner_name)) {
                    let is_cont = false;
                    if (sym := az.lookup(owner_name)) {
                        switch (sym) {
                            .Var => |vs| { is_cont = isContainerType(az, vs.ty); },
                            else => {},
                        }
                    }
                    if (is_cont) {
                        let msg = OwnedBytes.init(az.alloc);
                        msg.appendFmt("cannot mutate '{s}' because it is currently borrowed by '{s}'", .{ owner_name, borrow_name })?;
                        let cause = OwnedBytes.init(az.alloc);
                        cause.appendFmt("borrow '{s}' of '{s}' is still used later in this block.", .{ borrow_name, owner_name })?;
                        let help = OwnedBytes.init(az.alloc);
                        help.appendFmt("finish using '{s}' before mutating '{s}', or clone '{s}' first.", .{ borrow_name, owner_name, owner_name })?;
                        let sug = OwnedBytes.init(az.alloc);
                        sug.appendFmt("move all reads of '{s}' before mutating '{s}'", .{ borrow_name, owner_name })?;
                        * = az.emitDiag("E0202", msg.asSlice(), rec.span, cause.asSlice(), help.asSlice(), sug.asSlice())?;
                    }
                }
            }

            // 2. Check moving an owner while a borrow is live
            switch (az.pool.getStmt(stmt_id)) {
                .Var => |vid| {
                    const v = az.pool.getVarDecl(vid);
                    if (v.init_expr != NO_NODE) {
                        let moved_owner: []const u8 = "";
                        let moved_span = Span.empty();
                        let is_explicit_move = false;
                        switch (az.pool.getExpr(v.init_expr)) {
                            .Move => |inner| {
                                if (inner != NO_NODE) {
                                    switch (az.pool.getExpr(inner)) {
                                        .Ident => |id| {
                                            moved_owner = az.pool.identText(az.source, id);
                                            moved_span = id.span;
                                            is_explicit_move = true;
                                        },
                                        else => {},
                                    }
                                }
                            },
                            .Ident => |id| {
                                moved_owner = az.pool.identText(az.source, id);
                                moved_span = id.span;
                            },
                            else => {},
                        }
                        if (moved_owner.len > 0) {
                            if (borrow_name := findLiveBorrowOf(az, &active_borrows, &later_refs, moved_owner)) {
                                let is_owned_move = is_explicit_move;
                                if (!is_owned_move) {
                                    if (sym := az.lookup(moved_owner)) {
                                        switch (sym) {
                                            .Var => |vs| {
                                                is_owned_move = (findOwnedRaiiDestructor(az, vs.ty)?) != null;
                                            },
                                            else => {},
                                        }
                                    }
                                }
                                if (is_owned_move) {
                                    let msg = OwnedBytes.init(az.alloc);
                                    msg.appendFmt("cannot move '{s}' because it is currently borrowed by '{s}'", .{ moved_owner, borrow_name })?;
                                    let cause = OwnedBytes.init(az.alloc);
                                    cause.appendFmt("borrow '{s}' of '{s}' is still accessed later in this block (NLL).", .{ borrow_name, moved_owner })?;
                                    let help = OwnedBytes.init(az.alloc);
                                    help.appendFmt("ensure the last use of '{s}' occurs before moving '{s}'.", .{ borrow_name, moved_owner })?;
                                    let sug = OwnedBytes.init(az.alloc);
                                    sug.appendFmt("move all uses of '{s}' before moving '{s}'", .{ borrow_name, moved_owner })?;
                                    * = az.emitDiag("E0202", msg.asSlice(), moved_span, cause.asSlice(), help.asSlice(), sug.asSlice())?;
                                }
                            }
                        }
                    }
                },
                else => {},
            }
        }

        // Register new local borrows `let r = &owner;` / `let r = *owner;`
        switch (az.pool.getStmt(stmt_id)) {
            .Var => |vid| {
                const v = az.pool.getVarDecl(vid);
                if (v.pat != NO_NODE) {
                    switch (az.pool.getPattern(v.pat)) {
                        .Ident => |r_id| {
                            const rname = az.pool.identText(az.source, r_id);
                            let registered = false;
                            if (v.init_expr != NO_NODE) {
                                switch (az.pool.getExpr(v.init_expr)) {
                                    .Borrow => |b| {
                                        if (b.expr != NO_NODE) {
                                            switch (az.pool.getExpr(b.expr)) {
                                                .Ident => |oid| {
                                                    const oname = az.pool.identText(az.source, oid);
                                                    if (!std.mem.eql(u8, oname, "_")
                                                        && !std.mem.eql(u8, oname, "this")
                                                        && !std.mem.eql(u8, oname, "self"))
                                                    {
                                                        active_borrows.put(rname, az.ty_pool.internStr(oname)?)?;
                                                        registered = true;
                                                    }
                                                },
                                                else => {},
                                            }
                                        }
                                    },
                                    else => {},
                                }
                            }
                            if (!registered) * = active_borrows.remove(rname);
                        },
                        else => {},
                    }
                }
            },
            .Expr => |eid| {
                if (eid != NO_NODE) {
                    switch (az.pool.getExpr(eid)) {
                        .Bin => |b| {
                            if (b.op == BinaryOp.Assign && b.left != NO_NODE) {
                                switch (az.pool.getExpr(b.left)) {
                                    .Ident => |lid| {
                                        const lname = az.pool.identText(az.source, lid);
                                        let registered = false;
                                        if (b.right != NO_NODE) {
                                            switch (az.pool.getExpr(b.right)) {
                                                .Borrow => |br| {
                                                    if (br.expr != NO_NODE) {
                                                        switch (az.pool.getExpr(br.expr)) {
                                                            .Ident => |oid| {
                                                                const oname = az.pool.identText(az.source, oid);
                                                                if (!std.mem.eql(u8, oname, "_")
                                                                    && !std.mem.eql(u8, oname, "this")
                                                                    && !std.mem.eql(u8, oname, "self"))
                                                                {
                                                                    active_borrows.put(lname, az.ty_pool.internStr(oname)?)?;
                                                                    registered = true;
                                                                }
                                                            },
                                                            else => {},
                                                        }
                                                    }
                                                },
                                                else => {},
                                            }
                                        }
                                        if (!registered) * = active_borrows.remove(lname);
                                    },
                                    else => {},
                                }
                            }
                        },
                        else => {},
                    }
                }
            },
            else => {},
        }
    }
}

// ============================================================================
// Error Propagation (`?`, E0220) & Match Exhaustiveness (E0221)
// ============================================================================

pub fn checkQuestionErrorConversion(az: *Analyzer, inner: ExprId, span: Span): RaiiColError!bool {
    if (az.try_depth > 0 || az.current_return_ty == NO_SEMA_TYPE) return true;
    let dst_err_name: []const u8 = "";
    switch (az.ty_pool.get(az.current_return_ty)) {
        .ResultType => |rt| {
            if (rt.err_kind != SemaErrorKind.Named) return true;
            dst_err_name = az.ty_pool.strSlice(rt.err_name);
        },
        else => return true,
    }
    if (std.mem.eql(u8, dst_err_name, "Error")
        || std.mem.eql(u8, dst_err_name, "Err")
        || std.mem.eql(u8, dst_err_name, "AnyErr")
        || std.mem.eql(u8, dst_err_name, "anyerror"))
    {
        return true;
    }
    const inner_ty = (tryInferExprType(az, inner)?) orelse return true;
    let src_err_name: []const u8 = "";
    switch (az.ty_pool.get(inner_ty)) {
        .ResultType => |rt| {
            if (rt.err_kind != SemaErrorKind.Named) return true;
            src_err_name = az.ty_pool.strSlice(rt.err_name);
        },
        else => return true,
    }
    if (std.mem.eql(u8, src_err_name, dst_err_name)) return true;

    if (eidx := az.enums.get(dst_err_name)) {
        const einfo = az.enum_infos.items[eidx as usize];
        if (einfo.enum_id != NO_NODE) {
            const en = az.pool.getEnum(einfo.enum_id);
            const vids = az.pool.getIdSlice(en.variants);
            let has_from = false;
            let i: usize = 0;
            while (i < vids.len) : (i += 1) {
                const v = az.pool.getEnumVariant(vids[i]);
                if (fe := v.from_err) {
                    if (std.mem.eql(u8, az.pool.identText(az.source, fe), src_err_name)) {
                        has_from = true;
                        break;
                    }
                }
            }
            if (!has_from) {
                let msg = OwnedBytes.init(az.alloc);
                msg.appendFmt("cannot propagate error '{s}' into '{s}' via '?' without a 'from {s}' declaration", .{ src_err_name, dst_err_name, src_err_name })?;
                let cause = OwnedBytes.init(az.alloc);
                cause.appendFmt("enum '{s}' does not declare any variant with 'from {s}'.", .{ dst_err_name, src_err_name })?;
                let help = OwnedBytes.init(az.alloc);
                help.appendFmt("add a declarative conversion variant 'from {s}' to '{s}' or handle the error explicitly with 'catch' / 'switch'.", .{ src_err_name, dst_err_name })?;
                let sug = OwnedBytes.init(az.alloc);
                sug.appendFmt("add a conversion variant to enum '{s}': {s}({s}) from {s}", .{ dst_err_name, src_err_name, src_err_name, src_err_name })?;
                * = az.emitDiag("E0220", msg.asSlice(), span, cause.asSlice(), help.asSlice(), sug.asSlice())?;
                return false;
            }
        }
    }
    return true;
}

fn collectErrInnerPat(az: *Analyzer, pat_id: PatternId, covered: *ManagedStringMap<u8>, has_wild: *bool): RaiiColError!void {
    if (pat_id == NO_NODE) return;
    switch (az.pool.getPattern(pat_id)) {
        .Wildcard, .Ident, .TypeMatch, .Binding => { has_wild.* = true; },
        .Enum => |epid| {
            const ep = az.pool.getEnumPattern(epid);
            covered.put(az.pool.identText(az.source, ep.variant_name), 1)?;
        },
        .Or => |range| {
            const pids = az.pool.getIdSlice(range);
            let i: usize = 0;
            while (i < pids.len) : (i += 1) { collectErrInnerPat(az, pids[i], covered, has_wild)?; }
        },
        .Expr => |eid| {
            if (eid != NO_NODE) {
                switch (az.pool.getExpr(eid)) {
                    .Member => |mid| covered.put(az.pool.identText(az.source, az.pool.getMemberExpr(mid).prop), 1)?,
                    else => {},
                }
            }
        },
        else => {},
    }
}

fn collectArmPat(az: *Analyzer, pat_id: PatternId, has_null: *bool, covered: *ManagedStringMap<u8>, has_wild: *bool): RaiiColError!void {
    if (pat_id == NO_NODE) return;
    switch (az.pool.getPattern(pat_id)) {
        .Wildcard => { has_null.* = true; has_wild.* = true; },
        .Null => { has_null.* = true; },
        .Lit => |lit| { if (lit == .Null) has_null.* = true; },
        .Err => |inner| collectErrInnerPat(az, inner, covered, has_wild)?,
        .Enum => |epid| {
            const ep = az.pool.getEnumPattern(epid);
            covered.put(az.pool.identText(az.source, ep.variant_name), 1)?;
        },
        .Or => |range| {
            const pids = az.pool.getIdSlice(range);
            let i: usize = 0;
            while (i < pids.len) : (i += 1) { collectArmPat(az, pids[i], has_null, covered, has_wild)?; }
        },
        .Expr => |eid| {
            if (eid != NO_NODE) {
                switch (az.pool.getExpr(eid)) {
                    .Member => |mid| covered.put(az.pool.identText(az.source, az.pool.getMemberExpr(mid).prop), 1)?,
                    else => {},
                }
            }
        },
        else => {},
    }
}

pub fn checkMatchExhaustiveness(az: *Analyzer, match_id: MatchExprId): RaiiColError!bool {
    const m = az.pool.getMatchExpr(match_id);
    const disc_ty = (tryInferExprType(az, m.disc)?) orelse return true;
    let ok_ty: SemaTypeId = TY_UNKNOWN;
    let err_kind = SemaErrorKind.DefaultError;
    let err_name = SemaStr.empty();
    switch (az.ty_pool.get(disc_ty)) {
        .ResultType => |rt| {
            ok_ty = rt.ok_ty;
            err_kind = rt.err_kind;
            err_name = rt.err_name;
        },
        else => return true,
    }

    const arms = az.pool.getIdSlice(m.arms);
    let i: usize = 0;
    while (i < arms.len) : (i += 1) {
        const arm = az.pool.getMatchArm(arms[i]);
        if (arm.guard == NO_NODE && arm.pat != NO_NODE && az.pool.getPattern(arm.pat) == .Wildcard) {
            return true;
        }
    }

    const needs_null = az.ty_pool.get(ok_ty) == .Optional;
    let has_null = false;
    let has_err_wild = false;
    let covered = ManagedStringMap<u8>.init(az.alloc);

    let ai: usize = 0;
    while (ai < arms.len) : (ai += 1) {
        const arm = az.pool.getMatchArm(arms[ai]);
        if (arm.guard == NO_NODE) {
            collectArmPat(az, arm.pat, &has_null, &covered, &has_err_wild)?;
        }
    }

    let missing_buf = OwnedBytes.init(az.alloc);
    let missing_cnt: usize = 0;
    if (needs_null && !has_null) {
        missing_buf.appendSlice("null")?;
        missing_cnt += 1;
    }
    if (!has_err_wild && err_kind == SemaErrorKind.Named) {
        const ename = az.ty_pool.strSlice(err_name);
        if (eidx := az.enums.get(ename)) {
            const einfo = az.enum_infos.items[eidx as usize];
            const vnames = az.ty_pool.getStrList(einfo.variant_names);
            let vi: usize = 0;
            while (vi < vnames.len) : (vi += 1) {
                const vn = az.ty_pool.strSlice(vnames[vi]);
                if (!covered.contains(vn)) {
                    if (missing_cnt > 0) missing_buf.appendSlice(", ")?;
                    missing_buf.appendFmt("Err({s}.{s})", .{ ename, vn })?;
                    missing_cnt += 1;
                }
            }
        }
    }

    if (missing_cnt > 0) {
        let msg = OwnedBytes.init(az.alloc);
        msg.appendFmt("non-exhaustive switch expression: missing {s}", .{missing_buf.asSlice()})?;
        let cause = OwnedBytes.init(az.alloc);
        cause.appendFmt("switch on result/optional type does not cover all possible cases ({s}).", .{missing_buf.asSlice()})?;
        let sug = OwnedBytes.init(az.alloc);
        sug.appendFmt("add the missing arm(s) ({s}) or a wildcard '* => ...' arm", .{missing_buf.asSlice()})?;
        * = az.emitDiag("E0221", msg.asSlice(), m.span, cause.asSlice(), "handle every missing branch explicitly or add a wildcard '* => ...' fallback arm.", sug.asSlice())?;
        return false;
    }
    return true;
}

pub fn checkBorrowRules(az: *Analyzer, expr_id: ExprId): RaiiColError!bool {
    if (expr_id == NO_NODE) return true;
    switch (az.pool.getExpr(expr_id)) {
        .Index => |idx| return checkIndexExpr(az, idx.obj, idx.index, false, az.pool.exprSpan(expr_id)),
        .Call => |c| return checkAsyncIsolationForCall(az, c),
        .Builtin => |b| return checkAsyncIsolationForBuiltin(az, b),
        else => return true,
    }
}
