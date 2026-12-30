// cpc_cp/src/sema/expr_check.cp
// 1:1 lossless port of `analyze_expr` & instance-state reachability helpers from
// `cpc/src/sema/stmt_expr.rs`:
// Move/uninit/const/read-only borrow & receiver mutation checks, private member access,
// instance-method-called-on-type (E0219), generic trait-bound enforcement (E0301),
// SIMD builtin checks (`@fma`, `@dot`, `@l2sq`, `@splitAtMut`, E0320..E0323),
// reflection & unsafe pointer guards, `as` cast rules, and arrow/match/if expression analysis.

import std from "std";
import { OwnedBytes, ManagedVec, ManagedStringMap, RaiiColError } from "cap:col";
import { Span, NO_NODE } from "../span.cp";
import {
    IdRange, ExprId, StmtId, PatternId, FuncId, ClassId,
    BlockStmt, Field, BinaryOp, BinExpr, CallExpr, MemberExpr, BuiltinCall,
    VarDeclKind,
} from "../ast.cp";
import {
    SemaTypeId, NO_SEMA_TYPE, SemaStr,
    TY_F32, TY_F64, TY_STRING, TY_ANY, TY_UNKNOWN, TY_AUTO,
} from "./types.cp";
import { Analyzer, SymbolKind, VarState, spanKey } from "./state.cp";
import {
    emitUndefinedSymbol, emitCannotMutateReadOnly, emitParameterReassignment,
    emitUseOfMovedValue, emitConstAssignment, emitReservedIdent,
} from "./diag.cp";
import { isIntType, isNumericType, checkTraitBound, formatSemaType } from "./coerce.cp";
import { analyzePattern } from "./coerce_ext.cp";
import {
    checkIndexExpr, checkAsyncIsolationForCall, checkAsyncIsolationForBuiltin,
    extractNotNullVars, extractIsNullVars, isMutatingContainerMethod,
    isContainerType, checkBlockNllBorrows, checkQuestionErrorConversion,
    checkMatchExhaustiveness,
} from "./safety.cp";
import {
    cloneStringSet, restoreStringSet,
    checkStrictRaiiCall, checkStrictRaiiMember, checkStrictRaiiType,
    emitMissingElseInValueIf, emitReflectNotEnabled, emitUnsafeRequired,
    emitMutateWhileBorrowedInFor, emitPrivateAccess, emitCannotInstantiateStatic,
    emitInvalidCast, emitInstanceMethodCalledOnType, emitUseOfUninitVar,
} from "./safety_raii.cp";
import { tryInferExprType } from "./type_infer.cp";
import { analyzeBlock, analyzeStmt, checkHalfOpenCharPattern } from "./stmt_expr.cp";
import { bindMatchPattern } from "./decl.cp";

// ============================================================================
// Core Expression Semantic Check (`analyzeExprImpl`)
// ============================================================================

pub fn analyzeExprImpl(az: *Analyzer, expr_id: ExprId): RaiiColError!bool {
    if (expr_id == NO_NODE) return true;
    switch (az.pool.getExpr(expr_id)) {
        .Ident => |ident| {
            const nm = az.pool.identText(az.source, ident);
            if (az.moved_vars.contains(nm)) {
                emitUseOfMovedValue(az, nm, ident.span)?;
                return false;
            }
            if (az.uninit_vars.contains(nm)) {
                emitUseOfUninitVar(az, nm, ident.span)?;
                return false;
            }
            if (kind := az.lookup(nm)) {
                az.symbol_map.put(spanKey(ident.span), kind)?;
            }
            return true;
        },
        .Bin => |bin| return analyzeBinExpr(az, bin),
        .PipePlaceholder => |sp| {
            * = az.emitDiag(
                "E0206",
                "pipe placeholder '_' used outside pipeline '|>' expression",
                sp,
                "pipeline placeholder is only valid on the right-hand side of '|>'.",
                "move the expression into a '|>' pipeline or replace with an explicit variable.",
                "",
            )?;
            return false;
        },
        .Call => |call| return analyzeCallExpr(az, call),
        .OptCall => |call| return analyzeCallExpr(az, call),
        .New => |call| return analyzeNewExpr(az, call),
        .Member => |mid| return analyzeMemberExpr(az, mid),
        .OptMember => |mid| return analyzeMemberExpr(az, mid),
        .Slice => |sl| {
            if (!analyzeExprImpl(az, sl.obj)?) return false;
            if (sl.start != NO_NODE && !analyzeExprImpl(az, sl.start)?) return false;
            if (sl.end != NO_NODE && !analyzeExprImpl(az, sl.end)?) return false;
            if (!az.isInUnsafe()) {
                if (ty := tryInferExprType(az, sl.obj)?) {
                    const base_t = az.ty_pool.get(az.ty_pool.stripBorrow(ty));
                    if (base_t == .ManyRawPtr || base_t == .CPtr || base_t == .SentinelPtr || base_t == .RawPtr) {
                        emitUnsafeRequired(az, "Slicing raw pointer requires an unsafe block or unsafe function", sl.span)?;
                    }
                }
            }
            return true;
        },
        .Match => |mid| return analyzeMatchExpr(az, mid),
        .Array => |range| return analyzeExprList(az, range),
        .ArrayRepeat => |rep| {
            if (!analyzeExprImpl(az, rep.val)?) return false;
            return analyzeExprImpl(az, rep.count);
        },
        .Object => |range| return analyzeObjectFields(az, range),
        .Dict => |range| return analyzeObjectFields(az, range),
        .ComptimeMap => |cm| return analyzeObjectFields(az, cm.entries),
        .EnumInit => |ei_id| {
            const ei = az.pool.getEnumInit(ei_id);
            if (fs := ei.fields) {
                const cnt = fs.len as usize;
                let i: usize = 0;
                while (i < cnt) : (i += 1) {
                    const f = az.pool.getEnumInitField(az.pool.extra_ids.items[(fs.start as usize) + i]);
                    if (!analyzeExprImpl(az, f.val)?) return false;
                }
            }
            if (ts := ei.tuple_args) {
                if (!analyzeExprList(az, ts)?) return false;
            }
            return true;
        },
        .Index => |idx| {
            if (!analyzeExprImpl(az, idx.obj)?) return false;
            if (!analyzeExprImpl(az, idx.index)?) return false;
            const s1 = az.pool.exprSpan(idx.obj);
            const s2 = az.pool.exprSpan(idx.index);
            return checkIndexExpr(az, idx.obj, idx.index, false, Span.new(s1.start, s2.end));
        },
        .Question => |inner| {
            if (!analyzeExprImpl(az, inner)?) return false;
            return checkQuestionErrorConversion(az, inner, az.pool.exprSpan(inner));
        },
        .Await => |inner| return analyzeExprImpl(az, inner),
        .ErrWrap => |inner| return analyzeExprImpl(az, inner),
        .BoxNew => |inner| return analyzeExprImpl(az, inner),
        .Move => |inner| {
            if (!analyzeExprImpl(az, inner)?) return false;
            if (inner != NO_NODE) {
                switch (az.pool.getExpr(inner)) {
                    .Ident => |id| az.moved_vars.put(az.pool.identText(az.source, id), 1)?,
                    else => {},
                }
            }
            return true;
        },
        .Borrow => |b| {
            if (b.expr != NO_NODE) {
                switch (az.pool.getExpr(b.expr)) {
                    .Ident => |id| { * = az.uninit_vars.remove(az.pool.identText(az.source, id)); },
                    else => {},
                }
            }
            return analyzeExprImpl(az, b.expr);
        },
        .QuestionFallback => |qf| {
            if (!analyzeExprImpl(az, qf.expr)?) return false;
            return analyzeExprImpl(az, qf.fallback);
        },
        .NullCoalesce => |nc| {
            if (!analyzeExprImpl(az, nc.left)?) return false;
            return analyzeExprImpl(az, nc.right);
        },
        .Catch => |cid| {
            const ce = az.pool.getCatchExpr(cid);
            if (!analyzeExprImpl(az, ce.expr)?) return false;
            az.enterScope()?;
            if (ev := ce.err_ident) {
                const ename = az.pool.identText(az.source, ev);
                if (std.mem.eql(u8, ename, "err")) emitReservedIdent(az, ename, ev.span, true)?;
                az.define(ename, SymbolKind{
                    Var: VarState{ ty: TY_ANY, kind: VarDeclKind.Let, is_mut: ce.is_err_mut, decl_span: ev.span },
                }, ev.span)?;
            }
            const ok = analyzeStmt(az, ce.body)?;
            az.exitScope();
            return ok;
        },
        .Downcast => |did| return analyzeExprImpl(az, az.pool.getDowncastExpr(did).obj),
        .Builtin => |b| return analyzeBuiltinExpr(az, b),
        .ReflectType => |rt| return checkReflectType(az, rt.target_ty, rt.span),
        .TypeVal => |tv| {
            if (az.strict_raii && !az.isInUnsafe()) checkStrictRaiiType(az, tv.target_ty, tv.span)?;
            return true;
        },
        .ReflectOf => |ro| return checkReflectOf(az, ro.expr, ro.span),
        .Range => |r| {
            if (!analyzeExprImpl(az, r.start)?) return false;
            return analyzeExprImpl(az, r.end);
        },
        .Cast => |c| return analyzeCastExpr(az, c),
        .Neg => |inner| return analyzeExprImpl(az, inner),
        .BitNot => |inner| return analyzeExprImpl(az, inner),
        .Deref => |inner| {
            if (!analyzeExprImpl(az, inner)?) return false;
            if (ty := tryInferExprType(az, inner)?) {
                if (az.ty_pool.get(ty) == .RawPtr && !az.isInUnsafe()) {
                    emitUnsafeRequired(az, "Dereferencing raw pointer requires an unsafe block or unsafe function", az.pool.exprSpan(inner))?;
                    return false;
                }
            }
            return true;
        },
        .Unsafe => |b| {
            az.enterUnsafe();
            const ok = analyzeBlock(az, b)?;
            az.exitUnsafe();
            return ok;
        },
        .Comptime => |b| return analyzeBlock(az, b),
        .ComptimeExpr => |e| return analyzeExprImpl(az, e),
        .Arena => |b| return analyzeBlock(az, b),
        .Template => |tid| return analyzeExprList(az, az.pool.getTemplate(tid).expressions),
        .If => |iid| return analyzeIfExpr(az, iid),
        .LabeledBlock => |lbid| return analyzeBlock(az, az.pool.getLabeledBlock(lbid).block),
        .While => |wh| {
            const w = az.pool.getWhileStmt(wh.stmt);
            if (!analyzeExprImpl(az, w.cond)?) return false;
            az.enterLoop();
            let ok = true;
            if (w.continue_expr != NO_NODE && !analyzeExprImpl(az, w.continue_expr)?) ok = false;
            if (ok && !analyzeStmt(az, w.body)?) ok = false;
            az.exitLoop();
            if (ok && wh.else_expr != NO_NODE && !analyzeExprImpl(az, wh.else_expr)?) ok = false;
            return ok;
        },
        .LabeledBreak => |lbid| {
            const lb = az.pool.getLabeledBreak(lbid);
            if (lb.value != NO_NODE) return analyzeExprImpl(az, lb.value);
            return true;
        },
        .Arrow => |aid| return analyzeArrowExpr(az, aid),
        else => return true,
    }
}

fn analyzeExprList(az: *Analyzer, range: IdRange): RaiiColError!bool {
    const count = range.len as usize;
    let i: usize = 0;
    while (i < count) : (i += 1) {
        const eid = az.pool.extra_ids.items[(range.start as usize) + i];
        if (!analyzeExprImpl(az, eid)?) return false;
    }
    return true;
}

fn analyzeObjectFields(az: *Analyzer, range: IdRange): RaiiColError!bool {
    const count = range.len as usize;
    let i: usize = 0;
    while (i < count) : (i += 1) {
        const f = az.pool.getObjectField(az.pool.extra_ids.items[(range.start as usize) + i]);
        if (!analyzeExprImpl(az, f.val)?) return false;
    }
    return true;
}

// ============================================================================
// Binary, Call, New & Member Expression Checks
// ============================================================================

fn analyzeBinExpr(az: *Analyzer, bin: BinExpr): RaiiColError!bool {
    if (bin.op == BinaryOp.Assign && bin.left != NO_NODE) {
        switch (az.pool.getExpr(bin.left)) {
            .Ident => |id| {
                const nm = az.pool.identText(az.source, id);
                if (std.mem.eql(u8, nm, "_")) return analyzeExprImpl(az, bin.right);
                if (az.isReadOnlyFnParam(nm)) {
                    emitParameterReassignment(az, nm, bin.span)?;
                    return false;
                }
                if (sym := az.lookup(nm)) {
                    switch (sym) {
                        .Var => |vs| {
                            if (vs.kind == VarDeclKind.Const) {
                                emitConstAssignment(az, nm, bin.span)?;
                                return false;
                            }
                        },
                        else => {},
                    }
                }
                if (az.loop_borrowed_vars.contains(nm)) {
                    emitMutateWhileBorrowedInFor(az, nm, id.span)?;
                    return false;
                }
                az.clearKnownLength(nm);
                if (!analyzeExprImpl(az, bin.right)?) return false;
                * = az.uninit_vars.remove(nm);
                if (kind := az.lookup(nm)) az.symbol_map.put(spanKey(id.span), kind)?;
                return true;
            },
            .Member => |mid| {
                const mem = az.pool.getMemberExpr(mid);
                if (mem.obj != NO_NODE) {
                    switch (az.pool.getExpr(mem.obj)) {
                        .Ident => |oid| {
                            const onm = az.pool.identText(az.source, oid);
                            if ((std.mem.eql(u8, onm, "_") || std.mem.eql(u8, onm, "this"))
                                && !az.current_method_is_mut
                                && !az.current_class.isEmpty())
                            {
                                emitCannotMutateReadOnly(az, "_", bin.span)?;
                                return false;
                            }
                        },
                        else => {},
                    }
                }
            },
            .Index => |idx| {
                if (idx.obj != NO_NODE) {
                    switch (az.pool.getExpr(idx.obj)) {
                        .Ident => |oid| {
                            const onm = az.pool.identText(az.source, oid);
                            if (sym := az.lookup(onm)) {
                                switch (sym) {
                                    .Var => |vs| {
                                        if (vs.kind == VarDeclKind.Const) {
                                            emitConstAssignment(az, onm, bin.span)?;
                                            return false;
                                        }
                                    },
                                    else => {},
                                }
                            }
                        },
                        else => {},
                    }
                }
                if (!checkIndexExpr(az, idx.obj, idx.index, true, bin.span)?) return false;
            },
            else => {},
        }
    }

    if ((bin.op == BinaryOp.LogicalOr || bin.op == BinaryOp.Concat) && bin.left != NO_NODE) {
        let cur = bin.left;
        let rhs_stack = ManagedVec<ExprId>.init(az.alloc);
        rhs_stack.push(bin.right)?;
        while (cur != NO_NODE) {
            switch (az.pool.getExpr(cur)) {
                .Bin => |lb| {
                    if (lb.op != bin.op) break;
                    rhs_stack.push(lb.right)?;
                    cur = lb.left;
                },
                else => break,
            }
        }
        if (!analyzeExprImpl(az, cur)?) return false;
        let k = rhs_stack.len;
        while (k > 0) {
            k -= 1;
            if (!analyzeExprImpl(az, rhs_stack.items[k])?) return false;
        }
        return true;
    }

    if (!analyzeExprImpl(az, bin.left)?) return false;
    if (bin.op == BinaryOp.Pipe) {
        const pvar = az.pool.internStr("__pipe_mock")?;
        const transformed = az.pool.transformPipelineRhs(bin.right, pvar)?;
        return analyzeExprImpl(az, transformed);
    }
    if (bin.op == BinaryOp.LogicalAnd) {
        let not_null = ManagedVec<SemaStr>.init(az.alloc);
        extractNotNullVars(az, bin.left, &not_null)?;
        if (not_null.len > 0) {
            az.enterScope()?;
            let i: usize = 0;
            while (i < not_null.len) : (i += 1) {
                const nm = az.ty_pool.strSlice(not_null.items[i]);
                if (sym := az.lookup(nm)) {
                    switch (sym) {
                        .Var => |vs| {
                            let updated = vs;
                            updated.ty = az.ty_pool.unwrapOptional(vs.ty)?;
                            az.define(nm, SymbolKind{ Var: updated }, bin.span)?;
                        },
                        else => {},
                    }
                }
            }
            const ok = analyzeExprImpl(az, bin.right)?;
            az.exitScope();
            return ok;
        }
    }
    return analyzeExprImpl(az, bin.right);
}

fn checkGenericBoundsOnCall(az: *Analyzer, generic_params: IdRange, params_range: IdRange, args_range: IdRange, skip_recv: bool): RaiiColError!bool {
    if (generic_params.len == 0) return true;
    const gids = az.pool.getIdSlice(generic_params);
    const pids = az.pool.getIdSlice(params_range);
    const aids = az.pool.getIdSlice(args_range);

    let gi: usize = 0;
    while (gi < gids.len) : (gi += 1) {
        switch (az.pool.getGenericParam(gids[gi])) {
            .Type => |gt| {
                if (gt.bounds.len == 0) continue;
                const gname = az.pool.identText(az.source, gt.ident);
                const bids = az.pool.getIdSlice(gt.bounds);
                let arg_idx: usize = 0;
                let pi: usize = 0;
                while (pi < pids.len) : (pi += 1) {
                    const p = az.pool.getParam(pids[pi]);
                    if (skip_recv) {
                        const pnm = az.pool.identText(az.source, p.ident);
                        if (std.mem.eql(u8, pnm, "this") || std.mem.eql(u8, pnm, "_") || std.mem.eql(u8, pnm, "self")) continue;
                    }
                    if (arg_idx < aids.len && p.ty != NO_NODE) {
                        const p_sema = az.ty_pool.stripBorrow(az.astTypeToSemaType(p.ty)?);
                        switch (az.ty_pool.get(p_sema)) {
                            .Ref => |ps| {
                                if (std.mem.eql(u8, az.ty_pool.strSlice(ps), gname)) {
                                    if (arg_ty := tryInferExprType(az, aids[arg_idx])?) {
                                        let bi: usize = 0;
                                        while (bi < bids.len) : (bi += 1) {
                                            const bname = az.pool.identText(az.source, az.pool.getIdent(bids[bi]));
                                            if (!checkTraitBound(az, arg_ty, bname, az.pool.exprSpan(aids[arg_idx]))?) return false;
                                        }
                                    }
                                }
                            },
                            else => {},
                        }
                    }
                    arg_idx += 1;
                }
            },
            else => {},
        }
    }
    return true;
}

fn analyzeCallExpr(az: *Analyzer, call: CallExpr): RaiiColError!bool {
    if (!checkAsyncIsolationForCall(az, call)?) return false;
    if (az.strict_raii && !az.isInUnsafe()) checkStrictRaiiCall(az, call)?;
    if (call.callee == NO_NODE) return analyzeExprList(az, call.args);

    let skip_callee_analysis = false;
    switch (az.pool.getExpr(call.callee)) {
        .Ident => |fid| {
            const fname = az.pool.identText(az.source, fid);
            if ((std.mem.eql(u8, fname, "num") || std.mem.eql(u8, fname, "Number")) && az.lookup(fname) == null) {
                emitInvalidCast(az, "CP does not support 'num()' or 'Number()'. Use specific numeric types like i32(x), u32(x), usize(x), or f64(x).", call.span)?;
                return false;
            }
            if (sym := az.lookup(fname)) {
                switch (sym) {
                    .Func => |fidx| {
                        const sig = az.func_sigs.items[fidx as usize];
                        if (sig.is_unsafe && !az.isInUnsafe()) {
                            let msg = OwnedBytes.init(az.alloc);
                            msg.appendFmt("Call to unsafe function '{s}' requires an unsafe block or unsafe function", .{fname})?;
                            emitUnsafeRequired(az, msg.asSlice(), call.span)?;
                            return false;
                        }
                        if (sig.func_id != NO_NODE) {
                            const fdecl = az.pool.getFunc(sig.func_id);
                            if (!checkGenericBoundsOnCall(az, fdecl.generic_params, fdecl.params, call.args, false)?) return false;
                        }
                    },
                    else => {},
                }
            }
            const base = if (lt := std.mem.indexOfScalar(u8, fname, '<')) fname[0..lt] else fname;
            if (az.classes.contains(base) || std.mem.eql(u8, fname, "Error")) skip_callee_analysis = true;
        },
        .Member => |mid| {
            const mem = az.pool.getMemberExpr(mid);
            const prop = az.pool.identText(az.source, mem.prop);

            // Private method access check & method generic bounds
            if (oty := tryInferExprType(az, mem.obj)?) {
                const base_ty = switch (az.ty_pool.get(oty)) {
                    .BorrowType => |bt| bt.inner,
                    .RawPtr => |rp| rp.inner,
                    else => oty,
                };
                switch (az.ty_pool.get(base_ty)) {
                    .Ref => |cs| {
                        const cname = az.ty_pool.strSlice(cs);
                        if (cidx := az.classes.get(cname)) {
                            const info = az.class_infos.items[cidx as usize];
                            if (info.class_id != NO_NODE) {
                                const cls = az.pool.getClass(info.class_id);
                                const mids = az.pool.getIdSlice(cls.methods);
                                let mi: usize = 0;
                                while (mi < mids.len) : (mi += 1) {
                                    const m = az.pool.getFunc(mids[mi]);
                                    if (std.mem.eql(u8, az.pool.identText(az.source, m.ident), prop)) {
                                        const is_life = std.mem.eql(u8, prop, "init")
                                            || std.mem.eql(u8, prop, "release")
                                            || std.mem.eql(u8, prop, "_create")
                                            || std.mem.startsWith(u8, prop, "__");
                                        if (!m.is_pub && !is_life
                                            && (az.current_class.isEmpty() || !std.mem.eql(u8, az.ty_pool.strSlice(az.current_class), cname)))
                                        {
                                            let msg = OwnedBytes.init(az.alloc);
                                            msg.appendFmt("Cannot call private method '{s}' of class '{s}'", .{ prop, cname })?;
                                            emitPrivateAccess(az, msg.asSlice(), mem.prop.span)?;
                                            return false;
                                        }
                                        if (!checkGenericBoundsOnCall(az, m.generic_params, m.params, call.args, true)?) return false;
                                        break;
                                    }
                                }
                            }
                        }
                    },
                    else => {},
                }
            }

            // Mutating container method on loop-borrowed or read-only borrow var, plus InstanceMethodCalledOnType (E0219)
            if (mem.obj != NO_NODE) {
                switch (az.pool.getExpr(mem.obj)) {
                    .Ident => |oid| {
                        const oname = az.pool.identText(az.source, oid);
                        if (isMutatingContainerMethod(prop)) {
                            if (az.loop_borrowed_vars.contains(oname)) {
                                emitMutateWhileBorrowedInFor(az, oname, mem.prop.span)?;
                                return false;
                            }
                            if (sym := az.lookup(oname)) {
                                switch (sym) {
                                    .Var => |vs| {
                                        switch (az.ty_pool.get(vs.ty)) {
                                            .BorrowType => |bt| {
                                                if (!bt.is_mut && isContainerType(az, bt.inner)) {
                                                    let msg = OwnedBytes.init(az.alloc);
                                                    msg.appendFmt("cannot call mutating container method '{s}' through read-only borrow '{s}'", .{ prop, oname })?;
                                                    let cause = OwnedBytes.init(az.alloc);
                                                    cause.appendFmt("'{s}' is a read-only borrow ('&') and does not permit mutating container method '{s}'.", .{ oname, prop })?;
                                                    let help = OwnedBytes.init(az.alloc);
                                                    help.appendFmt("use a mutable borrow ('*v') instead of read-only borrow ('&v') when mutating via '{s}'.", .{oname})?;
                                                    let sug = OwnedBytes.init(az.alloc);
                                                    sug.appendFmt("declare '{s}' as a mutable borrow: 'let {s} = *<container>;'", .{ oname, oname })?;
                                                    * = az.emitDiag("E0201", msg.asSlice(), mem.prop.span, cause.asSlice(), help.asSlice(), sug.asSlice())?;
                                                    return false;
                                                }
                                            },
                                            else => {},
                                        }
                                    },
                                    else => {},
                                }
                            }
                        }

                        // Instance method called directly on type `TypeName.method(...)` (E0219)
                        const base_sym = if (lt := std.mem.indexOfScalar(u8, oname, '<')) oname[0..lt] else oname;
                        let is_var_sym = false;
                        if (s := az.lookup(base_sym)) { is_var_sym = (s == .Var); }
                        if (!is_var_sym) {
                            if (cidx := az.classes.get(base_sym)) {
                                const info = az.class_infos.items[cidx as usize];
                                if (info.class_id != NO_NODE) {
                                    const cls = az.pool.getClass(info.class_id);
                                    const mids = az.pool.getIdSlice(cls.methods);
                                    let mi: usize = 0;
                                    while (mi < mids.len) : (mi += 1) {
                                        const m_id = mids[mi];
                                        const m = az.pool.getFunc(m_id);
                                        if (std.mem.eql(u8, az.pool.identText(az.source, m.ident), prop)) {
                                            if (!m.is_static && !std.mem.startsWith(u8, prop, "__") && !std.mem.eql(u8, prop, "_create")) {
                                                let non_recv: usize = 0;
                                                const mpids = az.pool.getIdSlice(m.params);
                                                let pi: usize = 0;
                                                while (pi < mpids.len) : (pi += 1) {
                                                    const pnm = az.pool.identText(az.source, az.pool.getParam(mpids[pi]).ident);
                                                    if (!std.mem.eql(u8, pnm, "this") && !std.mem.eql(u8, pnm, "_") && !std.mem.eql(u8, pnm, "self")) {
                                                        non_recv += 1;
                                                    }
                                                }
                                                const call_args = az.pool.getIdSlice(call.args);
                                                if (call_args.len <= non_recv) {
                                                    let is_ufcs = false;
                                                    if (call_args.len > 0) {
                                                        if (aty := tryInferExprType(az, call_args[0])?) {
                                                            switch (az.ty_pool.get(az.ty_pool.stripBorrow(aty))) {
                                                                .Ref => |rs| { is_ufcs = std.mem.eql(u8, az.ty_pool.strSlice(rs), base_sym); },
                                                                else => {},
                                                            }
                                                        }
                                                    }
                                                    if (!is_ufcs) {
                                                        const uses_inst = methodReferencesInstanceState(az, m_id, info.class_id)?;
                                                        emitInstanceMethodCalledOnType(az, base_sym, prop, uses_inst, call.span)?;
                                                        return false;
                                                    }
                                                }
                                            }
                                            break;
                                        }
                                    }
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

    if (!skip_callee_analysis && !analyzeExprImpl(az, call.callee)?) return false;
    return analyzeExprList(az, call.args);
}

fn analyzeNewExpr(az: *Analyzer, call: CallExpr): RaiiColError!bool {
    let skip_callee = false;
    if (call.callee != NO_NODE) {
        switch (az.pool.getExpr(call.callee)) {
            .Ident => |id| {
                const nm = az.pool.identText(az.source, id);
                const base = if (lt := std.mem.indexOfScalar(u8, nm, '<')) nm[0..lt] else nm;
                if (cidx := az.classes.get(base)) {
                    const info = az.class_infos.items[cidx as usize];
                    if (info.is_static) {
                        emitCannotInstantiateStatic(az, nm, call.span)?;
                        return false;
                    }
                    if (info.class_id != NO_NODE) {
                        const cls = az.pool.getClass(info.class_id);
                        if (cls.generic_params.len > 0) {
                            const mids = az.pool.getIdSlice(cls.methods);
                            let mi: usize = 0;
                            while (mi < mids.len) : (mi += 1) {
                                const m = az.pool.getFunc(mids[mi]);
                                if (std.mem.eql(u8, az.pool.identText(az.source, m.ident), "init")) {
                                    if (!checkGenericBoundsOnCall(az, cls.generic_params, m.params, call.args, true)?) return false;
                                    break;
                                }
                            }
                        }
                    }
                    skip_callee = true;
                } else if (std.mem.eql(u8, nm, "Error")) {
                    skip_callee = true;
                }
            },
            else => {},
        }
    }
    if (!skip_callee && !analyzeExprImpl(az, call.callee)?) return false;
    return analyzeExprList(az, call.args);
}

fn analyzeMemberExpr(az: *Analyzer, mid: u32): RaiiColError!bool {
    const member = az.pool.getMemberExpr(mid);
    if (az.strict_raii && !az.isInUnsafe()) checkStrictRaiiMember(az, member)?;
    if (!analyzeExprImpl(az, member.obj)?) return false;
    if (oty := tryInferExprType(az, member.obj)?) {
        const base_ty = switch (az.ty_pool.get(oty)) {
            .BorrowType => |bt| bt.inner,
            .RawPtr => |rp| rp.inner,
            else => oty,
        };
        switch (az.ty_pool.get(base_ty)) {
            .Ref => |cs| {
                const cname = az.ty_pool.strSlice(cs);
                if (cidx := az.classes.get(cname)) {
                    const flds = az.ty_pool.getFieldList(az.class_infos.items[cidx as usize].fields);
                    const prop = az.pool.identText(az.source, member.prop);
                    let fi: usize = 0;
                    while (fi < flds.len) : (fi += 1) {
                        if (std.mem.eql(u8, az.ty_pool.strSlice(flds[fi].name), prop)) {
                            if (!flds[fi].is_pub
                                && (az.current_class.isEmpty() || !std.mem.eql(u8, az.ty_pool.strSlice(az.current_class), cname)))
                            {
                                let msg = OwnedBytes.init(az.alloc);
                                msg.appendFmt("Cannot access private field '{s}' of class '{s}'", .{ prop, cname })?;
                                emitPrivateAccess(az, msg.asSlice(), member.prop.span)?;
                                return false;
                            }
                            break;
                        }
                    }
                }
            },
            else => {},
        }
    }
    return true;
}

// ============================================================================
// Builtin, Reflect, Cast, Match, If & Arrow Expression Checks
// ============================================================================

fn analyzeBuiltinExpr(az: *Analyzer, call: BuiltinCall): RaiiColError!bool {
    if (!checkAsyncIsolationForBuiltin(az, call)?) return false;
    const bname = az.pool.strSlice(az.source, call.name);
    if ((std.mem.eql(u8, bname, "@ptrCast") || std.mem.eql(u8, bname, "@alignCast")
        || std.mem.eql(u8, bname, "@intFromPtr") || std.mem.eql(u8, bname, "@ptrFromInt")
        || std.mem.eql(u8, bname, "@constCast")) && !az.isInUnsafe())
    {
        let msg = OwnedBytes.init(az.alloc);
        msg.appendFmt("Unsafe builtin '{s}' requires an unsafe block or unsafe function", .{bname})?;
        emitUnsafeRequired(az, msg.asSlice(), call.span)?;
    }
    if (!analyzeExprList(az, call.args)?) return false;

    const args = az.pool.getIdSlice(call.args);
    if (std.mem.eql(u8, bname, "@fma")) {
        if (args.len != 3) {
            let msg = OwnedBytes.init(az.alloc);
            msg.appendFmt("builtin '@fma' expects 3 arguments (a, b, c), found {d}", .{args.len})?;
            * = az.emitDiag("E0320", msg.asSlice(), call.span, "hardware fused multiply-add computes (a * b) + c and requires exactly 3 operands.", "pass 3 floating-point scalars (f32/f64) or SIMD vectors of the same type.", "usage: @fma(a, b, c)")?;
        } else {
            let seen_float: SemaTypeId = NO_SEMA_TYPE;
            let i: usize = 0;
            while (i < args.len) : (i += 1) {
                const a = args[i];
                if (a != NO_NODE && az.pool.getExpr(a) == .Lit) continue;
                const ty = (tryInferExprType(az, a)?) orelse TY_UNKNOWN;
                if (ty == TY_F32 || ty == TY_F64) {
                    if (seen_float != NO_SEMA_TYPE && seen_float != ty) {
                        let ts = OwnedBytes.init(az.alloc);
                        formatSemaType(az, ty, &ts)?;
                        let ps = OwnedBytes.init(az.alloc);
                        formatSemaType(az, seen_float, &ps)?;
                        let msg = OwnedBytes.init(az.alloc);
                        msg.appendFmt("builtin '@fma' operand {d} has type '{s}', conflicting with '{s}'", .{ i + 1, ts.asSlice(), ps.asSlice() })?;
                        * = az.emitDiag("E0322", msg.asSlice(), call.span, "all '@fma(a, b, c)' operands must share the exact same floating-point type.", "cast mismatched operands to the same precision (f32 or f64).", "")?;
                    } else if (seen_float == NO_SEMA_TYPE) {
                        seen_float = ty;
                    }
                } else if (ty != TY_UNKNOWN && ty != TY_ANY && az.ty_pool.get(ty) != .Ref) {
                    let ts = OwnedBytes.init(az.alloc);
                    formatSemaType(az, ty, &ts)?;
                    let msg = OwnedBytes.init(az.alloc);
                    msg.appendFmt("builtin '@fma' expects floating-point operand, found '{s}'", .{ts.asSlice()})?;
                    * = az.emitDiag("E0321", msg.asSlice(), call.span, "'@fma' maps to hardware FMA (@mulAdd) and only supports f32, f64, or @Vector(N, f32/f64).", "convert integer operands to f32/f64 before calling '@fma'.", "use 'x as f64' (or 'x as f32') for numeric operands.")?;
                }
            }
        }
    } else if (std.mem.eql(u8, bname, "@dot") || std.mem.eql(u8, bname, "@l2sq")) {
        if (args.len != 2) {
            let msg = OwnedBytes.init(az.alloc);
            msg.appendFmt("builtin '{s}' expects 2 slice arguments (a, b), found {d}", .{ bname, args.len })?;
            * = az.emitDiag("E0320", msg.asSlice(), call.span, "SIMD reduction operates across two equal-element floating-point slices.", "pass two f32 or f64 slices.", "")?;
        } else {
            let seen_elem: SemaTypeId = NO_SEMA_TYPE;
            let i: usize = 0;
            while (i < args.len) : (i += 1) {
                const ty = (tryInferExprType(az, args[i])?) orelse TY_UNKNOWN;
                if (ty == TY_UNKNOWN || ty == TY_ANY || az.ty_pool.get(ty) == .Ref) continue;
                let cur = ty;
                let elem_opt: SemaTypeId? = null;
                let d: usize = 0;
                while (d < 16) : (d += 1) {
                    switch (az.ty_pool.get(cur)) {
                        .BorrowType => |bt| { cur = bt.inner; },
                        .RawPtr => |rp| { if (rp.depth == 1) cur = rp.inner else break; },
                        .Slice => |e| { elem_opt = e; break; },
                        .FixedArray => |fa| { elem_opt = fa.elem; break; },
                        else => break,
                    }
                }
                if (elem := elem_opt) {
                    if (elem == TY_F32 || elem == TY_F64) {
                        if (seen_elem != NO_SEMA_TYPE && seen_elem != elem) {
                            let es = OwnedBytes.init(az.alloc);
                            formatSemaType(az, elem, &es)?;
                            let ps = OwnedBytes.init(az.alloc);
                            formatSemaType(az, seen_elem, &ps)?;
                            let msg = OwnedBytes.init(az.alloc);
                            msg.appendFmt("builtin '{s}' slice argument {d} has element type '{s}', conflicting with '{s}'", .{ bname, i + 1, es.asSlice(), ps.asSlice() })?;
                            * = az.emitDiag("E0322", msg.asSlice(), call.span, "both slices must have the exact same floating-point element type.", "ensure both inputs are []const f32 (or both []const f64).", "")?;
                        } else if (seen_elem == NO_SEMA_TYPE) {
                            seen_elem = elem;
                        }
                    } else if (elem != TY_UNKNOWN && elem != TY_ANY && az.ty_pool.get(elem) != .Ref) {
                        let es = OwnedBytes.init(az.alloc);
                        formatSemaType(az, elem, &es)?;
                        let msg = OwnedBytes.init(az.alloc);
                        msg.appendFmt("builtin '{s}' expects f32 or f64 slice elements, found '{s}'", .{ bname, es.asSlice() })?;
                        * = az.emitDiag("E0321", msg.asSlice(), call.span, "SIMD vector reductions require f32 or f64 slices.", "use '[]const f32' or '[]const f64' slices.", "")?;
                    }
                } else {
                    let ts = OwnedBytes.init(az.alloc);
                    formatSemaType(az, ty, &ts)?;
                    let msg = OwnedBytes.init(az.alloc);
                    msg.appendFmt("builtin '{s}' expects a floating-point slice or array, found '{s}'", .{ bname, ts.asSlice() })?;
                    * = az.emitDiag("E0321", msg.asSlice(), call.span, "operates on contiguous floating-point slices.", "pass a slice (e.g., vec[0..]).", "")?;
                }
            }
        }
    } else if (std.mem.eql(u8, bname, "@splitAtMut")) {
        if (args.len != 2) {
            let msg = OwnedBytes.init(az.alloc);
            msg.appendFmt("builtin '@splitAtMut' expects 2 arguments (slice, mid), found {d}", .{args.len})?;
            * = az.emitDiag("E0320", msg.asSlice(), call.span, "'@splitAtMut' splits a mutable slice into two disjoint mutable sub-slices.", "pass a mutable slice and an integer split index.", "usage: let [left, right] = @splitAtMut(buf, mid);")?;
        } else {
            const t0 = (tryInferExprType(az, args[0])?) orelse TY_UNKNOWN;
            if (t0 != TY_UNKNOWN && t0 != TY_ANY && az.ty_pool.get(t0) != .Ref) {
                const is_const_borrow = switch (az.ty_pool.get(t0)) {
                    .BorrowType => |bt| !bt.is_mut,
                    else => false,
                };
                if (is_const_borrow) {
                    let ts = OwnedBytes.init(az.alloc);
                    formatSemaType(az, t0, &ts)?;
                    let msg = OwnedBytes.init(az.alloc);
                    msg.appendFmt("builtin '@splitAtMut' cannot mutably split read-only borrow '{s}'", .{ts.asSlice()})?;
                    * = az.emitDiag("E0323", msg.asSlice(), call.span, "'@splitAtMut' returns two mutable slices and requires a mutable slice or mutable borrow.", "declare the parameter as '[]T' or '*[]T'.", "change '[]const T' to '*[]T' before calling '@splitAtMut'.")?;
                } else {
                    let cur = t0;
                    let is_sl = false;
                    let d: usize = 0;
                    while (d < 16) : (d += 1) {
                        switch (az.ty_pool.get(cur)) {
                            .BorrowType => |bt| { cur = bt.inner; },
                            .RawPtr => |rp| { if (rp.depth == 1) cur = rp.inner else break; },
                            .Slice, .FixedArray => { is_sl = true; break; },
                            else => break,
                        }
                    }
                    if (!is_sl) {
                        let ts = OwnedBytes.init(az.alloc);
                        formatSemaType(az, t0, &ts)?;
                        let msg = OwnedBytes.init(az.alloc);
                        msg.appendFmt("builtin '@splitAtMut' expects a mutable slice or array, found '{s}'", .{ts.asSlice()})?;
                        * = az.emitDiag("E0321", msg.asSlice(), call.span, "'@splitAtMut' operates on contiguous mutable slices.", "pass a mutable slice (e.g., buf[0..]).", "")?;
                    }
                }
            }
            const t1 = (tryInferExprType(az, args[1])?) orelse TY_UNKNOWN;
            if (t1 != TY_UNKNOWN && t1 != TY_ANY && az.ty_pool.get(t1) != .Ref && !isIntType(az, t1)) {
                let ts = OwnedBytes.init(az.alloc);
                formatSemaType(az, t1, &ts)?;
                let msg = OwnedBytes.init(az.alloc);
                msg.appendFmt("builtin '@splitAtMut' split index 'mid' must be an integer, found '{s}'", .{ts.asSlice()})?;
                * = az.emitDiag("E0321", msg.asSlice(), call.span, "the second argument to '@splitAtMut(slice, mid)' is the element index.", "pass a usize or integer index.", "cast the index to usize, e.g., @splitAtMut(buf, mid as usize).")?;
            }
        }
    }
    return true;
}

fn checkReflectType(az: *Analyzer, ast_ty: u32, span: Span): RaiiColError!bool {
    const ty = az.astTypeToSemaType(ast_ty)?;
    switch (az.ty_pool.get(ty)) {
        .Ref => |s| {
            const tname = az.ty_pool.strSlice(s);
            if (cidx := az.classes.get(tname)) {
                if (!az.class_infos.items[cidx as usize].has_reflect) {
                    emitReflectNotEnabled(az, tname, span)?;
                    return false;
                }
                return true;
            }
            emitUndefinedSymbol(az, tname, span)?;
            return false;
        },
        else => {
            let ts = OwnedBytes.init(az.alloc);
            formatSemaType(az, ty, &ts)?;
            emitReflectNotEnabled(az, ts.asSlice(), span)?;
            return false;
        },
    }
}

fn checkReflectOf(az: *Analyzer, expr_id: ExprId, span: Span): RaiiColError!bool {
    if (!analyzeExprImpl(az, expr_id)?) return false;
    const ty = (tryInferExprType(az, expr_id)?) orelse TY_UNKNOWN;
    const inner = az.ty_pool.stripBorrow(ty);
    switch (az.ty_pool.get(inner)) {
        .Ref => |s| {
            const tname = az.ty_pool.strSlice(s);
            if (cidx := az.classes.get(tname)) {
                if (!az.class_infos.items[cidx as usize].has_reflect) {
                    emitReflectNotEnabled(az, tname, span)?;
                    return false;
                }
                return true;
            }
            emitUndefinedSymbol(az, tname, span)?;
            return false;
        },
        else => {
            let ts = OwnedBytes.init(az.alloc);
            formatSemaType(az, inner, &ts)?;
            emitReflectNotEnabled(az, ts.asSlice(), span)?;
            return false;
        },
    }
}

fn analyzeCastExpr(az: *Analyzer, c: anytype): RaiiColError!bool {
    if (!analyzeExprImpl(az, c.expr)?) return false;
    if (az.strict_raii && !az.isInUnsafe()) checkStrictRaiiType(az, c.target_ty, c.span)?;
    const src_ty = (tryInferExprType(az, c.expr)?) orelse TY_UNKNOWN;
    const target_ty = az.astTypeToSemaType(c.target_ty)?;

    if ((az.ty_pool.get(src_ty) == .RawPtr || az.ty_pool.get(target_ty) == .RawPtr) && !az.isInUnsafe()) {
        emitUnsafeRequired(az, "Raw pointer casting is only allowed inside unsafe block", c.span)?;
        return false;
    }
    if (src_ty == TY_STRING && isNumericType(az, target_ty)) {
        let ts = OwnedBytes.init(az.alloc);
        formatSemaType(az, target_ty, &ts)?;
        let msg = OwnedBytes.init(az.alloc);
        msg.appendFmt("Cannot cast 'string' to numeric type '{s}' via 'as'; use '{s}.parse(...) ?' instead", .{ ts.asSlice(), ts.asSlice() })?;
        emitInvalidCast(az, msg.asSlice(), c.span)?;
        return false;
    }
    if (isNumericType(az, src_ty) && target_ty == TY_STRING) {
        let ss = OwnedBytes.init(az.alloc);
        formatSemaType(az, src_ty, &ss)?;
        let msg = OwnedBytes.init(az.alloc);
        msg.appendFmt("Cannot cast numeric type '{s}' to 'string' via 'as'; use '.to_string()' instead", .{ss.asSlice()})?;
        emitInvalidCast(az, msg.asSlice(), c.span)?;
        return false;
    }
    return true;
}

fn analyzeMatchExpr(az: *Analyzer, mid: u32): RaiiColError!bool {
    const m = az.pool.getMatchExpr(mid);
    if (!analyzeExprImpl(az, m.disc)?) return false;
    if (!checkMatchExhaustiveness(az, mid)?) return false;
    let before_uninit = cloneStringSet(az.alloc, &az.uninit_vars)?;
    const arm_count = m.arms.len as usize;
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
        if (arm.guard != NO_NODE && !analyzeExprImpl(az, arm.guard)?) ok = false;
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
                else => { if (!analyzeStmt(az, arm.body)?) ok = false; },
            }
        }
        az.exitScope();
    }
    restoreStringSet(&az.uninit_vars, &before_uninit)?;
    return ok;
}

fn analyzeIfExpr(az: *Analyzer, iid: u32): RaiiColError!bool {
    const ie = az.pool.getIfExpr(iid);
    if (ie.alt == NO_NODE) emitMissingElseInValueIf(az, ie.span)?;
    if (!analyzeExprImpl(az, ie.cond)?) return false;

    let not_null = ManagedVec<SemaStr>.init(az.alloc);
    let is_null = ManagedVec<SemaStr>.init(az.alloc);
    extractNotNullVars(az, ie.cond, &not_null)?;
    extractIsNullVars(az, ie.cond, &is_null)?;

    let ok = true;
    if (not_null.len > 0) {
        az.enterScope()?;
        let i: usize = 0;
        while (i < not_null.len) : (i += 1) {
            const nm = az.ty_pool.strSlice(not_null.items[i]);
            if (sym := az.lookup(nm)) {
                switch (sym) {
                    .Var => |vs| {
                        let updated = vs;
                        updated.ty = az.ty_pool.unwrapOptional(vs.ty)?;
                        az.define(nm, SymbolKind{ Var: updated }, Span.empty())?;
                    },
                    else => {},
                }
            }
        }
        if (!analyzeExprImpl(az, ie.cons)?) ok = false;
        az.exitScope();
    } else {
        if (!analyzeExprImpl(az, ie.cons)?) ok = false;
    }

    if (ie.alt != NO_NODE) {
        if (is_null.len > 0) {
            az.enterScope()?;
            let i: usize = 0;
            while (i < is_null.len) : (i += 1) {
                const nm = az.ty_pool.strSlice(is_null.items[i]);
                if (sym := az.lookup(nm)) {
                    switch (sym) {
                        .Var => |vs| {
                            let updated = vs;
                            updated.ty = az.ty_pool.unwrapOptional(vs.ty)?;
                            az.define(nm, SymbolKind{ Var: updated }, Span.empty())?;
                        },
                        else => {},
                    }
                }
            }
            if (!analyzeExprImpl(az, ie.alt)?) ok = false;
            az.exitScope();
        } else {
            if (!analyzeExprImpl(az, ie.alt)?) ok = false;
        }
    }
    return ok;
}

fn analyzeArrowExpr(az: *Analyzer, aid: u32): RaiiColError!bool {
    const arrow = az.pool.getArrowExpr(aid);
    const old_ret = az.current_return_ty;
    const old_try = az.try_depth;
    let old_uninit = cloneStringSet(az.alloc, &az.uninit_vars)?;

    az.current_return_ty = if (arrow.return_type != NO_NODE) az.astTypeToSemaType(arrow.return_type)? else NO_SEMA_TYPE;
    az.try_depth = 0;
    az.enterScope()?;

    let ok = true;
    const pcnt = arrow.params.len as usize;
    let i: usize = 0;
    while (i < pcnt) : (i += 1) {
        const pid = az.pool.extra_ids.items[(arrow.params.start as usize) + i];
        if (!analyzePattern(az, pid, TY_AUTO, VarDeclKind.Let)?) ok = false;
    }
    if (ok) {
        ok = switch (arrow.body) {
            .Expr => |e| analyzeExprImpl(az, e)?,
            .Block => |b| analyzeBlock(az, b)?,
        };
    }

    az.exitScope();
    az.current_return_ty = old_ret;
    az.try_depth = old_try;
    restoreStringSet(&az.uninit_vars, &old_uninit)?;
    return ok;
}

// ============================================================================
// Instance-State Reachability Analysis (for E0219 suggestion)
// ============================================================================

fn methodReferencesInstanceState(az: *Analyzer, fn_id: FuncId, cls_id: ClassId): RaiiColError!bool {
    const m = az.pool.getFunc(fn_id);
    const pids = az.pool.getIdSlice(m.params);
    let shadowed = ManagedStringMap<u8>.init(az.alloc);
    let pi: usize = 0;
    while (pi < pids.len) : (pi += 1) {
        const pnm = az.pool.identText(az.source, az.pool.getParam(pids[pi]).ident);
        if (std.mem.eql(u8, pnm, "_") || std.mem.eql(u8, pnm, "this") || std.mem.eql(u8, pnm, "self")) {
            return true;
        }
        shadowed.put(pnm, 1)?;
    }

    const cls = az.pool.getClass(cls_id);
    let inst_names = ManagedStringMap<u8>.init(az.alloc);
    const fids = az.pool.getIdSlice(cls.fields);
    let fi: usize = 0;
    while (fi < fids.len) : (fi += 1) {
        const f: Field = az.pool.getField(fids[fi]);
        if (!f.is_static) inst_names.put(az.pool.identText(az.source, f.ident), 1)?;
    }
    const mids = az.pool.getIdSlice(cls.methods);
    let mi: usize = 0;
    while (mi < mids.len) : (mi += 1) {
        const other = az.pool.getFunc(mids[mi]);
        if (!other.is_static) inst_names.put(az.pool.identText(az.source, other.ident), 1)?;
    }
    return blockUsesInstanceState(az, m.body, &inst_names, &shadowed);
}

fn collectPatternIdents(az: *Analyzer, pat_id: PatternId, out: *ManagedStringMap<u8>): RaiiColError!void {
    if (pat_id == NO_NODE) return;
    switch (az.pool.getPattern(pat_id)) {
        .Ident => |id| out.put(az.pool.identText(az.source, id), 1)?,
        .Tuple => |r| {
            const ids = az.pool.getIdSlice(r);
            let i: usize = 0;
            while (i < ids.len) : (i += 1) { collectPatternIdents(az, ids[i], out)?; }
        },
        .Array => |r| {
            const ids = az.pool.getIdSlice(r);
            let i: usize = 0;
            while (i < ids.len) : (i += 1) { collectPatternIdents(az, ids[i], out)?; }
        },
        .Or => |r| {
            const ids = az.pool.getIdSlice(r);
            let i: usize = 0;
            while (i < ids.len) : (i += 1) { collectPatternIdents(az, ids[i], out)?; }
        },
        .Object => |r| {
            const ids = az.pool.getIdSlice(r);
            let i: usize = 0;
            while (i < ids.len) : (i += 1) {
                const p = az.pool.getObjectPatProp(ids[i]);
                if (p.val != NO_NODE) collectPatternIdents(az, p.val, out)? else out.put(az.pool.identText(az.source, p.key), 1)?;
            }
        },
        .Rest => |inner| collectPatternIdents(az, inner, out)?,
        .Err => |inner| collectPatternIdents(az, inner, out)?,
        .Binding => |bp| {
            out.put(az.pool.identText(az.source, bp.ident), 1)?;
            collectPatternIdents(az, bp.subpat, out)?;
        },
        .TypeMatch => |tm| out.put(az.pool.identText(az.source, tm.ident), 1)?,
        else => {},
    }
}

fn blockUsesInstanceState(az: *Analyzer, blk: BlockStmt, inst_names: &ManagedStringMap<u8>, outer_shadowed: &ManagedStringMap<u8>): RaiiColError!bool {
    let shadowed = cloneStringSet(az.alloc, outer_shadowed)?;
    const sids = az.pool.getIdSlice(blk.body);
    let i: usize = 0;
    while (i < sids.len) : (i += 1) {
        const sid = sids[i];
        switch (az.pool.getStmt(sid)) {
            .Var => |vid| {
                const v = az.pool.getVarDecl(vid);
                if (v.init_expr != NO_NODE && exprUsesInstanceState(az, v.init_expr, inst_names, &shadowed)?) return true;
                collectPatternIdents(az, v.pat, &shadowed)?;
            },
            else => {
                if (stmtUsesInstanceState(az, sid, inst_names, &shadowed)?) return true;
            },
        }
    }
    return false;
}

fn stmtUsesInstanceState(az: *Analyzer, stmt_id: StmtId, inst_names: &ManagedStringMap<u8>, shadowed: &ManagedStringMap<u8>): RaiiColError!bool {
    if (stmt_id == NO_NODE) return false;
    switch (az.pool.getStmt(stmt_id)) {
        .Expr => |e| return exprUsesInstanceState(az, e, inst_names, shadowed),
        .Return => |r| return r.arg != NO_NODE && exprUsesInstanceState(az, r.arg, inst_names, shadowed)?,
        .Defer => |s| return stmtUsesInstanceState(az, s, inst_names, shadowed),
        .ErrDefer => |s| return stmtUsesInstanceState(az, s, inst_names, shadowed),
        .Block => |b| return blockUsesInstanceState(az, b, inst_names, shadowed),
        .UnsafeBlock => |b| return blockUsesInstanceState(az, b, inst_names, shadowed),
        .ComptimeBlock => |b| return blockUsesInstanceState(az, b, inst_names, shadowed),
        .ArenaBlock => |b| return blockUsesInstanceState(az, b, inst_names, shadowed),
        .If => |iid| {
            const s = az.pool.getIfStmt(iid);
            if (exprUsesInstanceState(az, s.cond, inst_names, shadowed)?) return true;
            let inner = cloneStringSet(az.alloc, shadowed)?;
            if (cap := s.capture) inner.put(az.pool.identText(az.source, cap), 1)?;
            if (stmtUsesInstanceState(az, s.cons, inst_names, &inner)?) return true;
            return s.alt != NO_NODE && stmtUsesInstanceState(az, s.alt, inst_names, shadowed)?;
        },
        .While => |wid| {
            const w = az.pool.getWhileStmt(wid);
            if (exprUsesInstanceState(az, w.cond, inst_names, shadowed)?) return true;
            let inner = cloneStringSet(az.alloc, shadowed)?;
            if (cap := w.capture) inner.put(az.pool.identText(az.source, cap), 1)?;
            if (stmtUsesInstanceState(az, w.body, inst_names, &inner)?) return true;
            return w.continue_expr != NO_NODE && exprUsesInstanceState(az, w.continue_expr, inst_names, &inner)?;
        },
        .For => |fid| {
            const f = az.pool.getForStmt(fid);
            if (exprUsesInstanceState(az, f.expr, inst_names, shadowed)?) return true;
            let inner = cloneStringSet(az.alloc, shadowed)?;
            collectPatternIdents(az, f.pat, &inner)?;
            return stmtUsesInstanceState(az, f.body, inst_names, &inner);
        },
        .Match => |mid| {
            const m = az.pool.getMatchExpr(mid);
            if (exprUsesInstanceState(az, m.disc, inst_names, shadowed)?) return true;
            const arms = az.pool.getIdSlice(m.arms);
            let i: usize = 0;
            while (i < arms.len) : (i += 1) {
                const arm = az.pool.getMatchArm(arms[i]);
                let inner = cloneStringSet(az.alloc, shadowed)?;
                collectPatternIdents(az, arm.pat, &inner)?;
                if (arm.guard != NO_NODE && exprUsesInstanceState(az, arm.guard, inst_names, &inner)?) return true;
                if (stmtUsesInstanceState(az, arm.body, inst_names, &inner)?) return true;
            }
            return false;
        },
        .Var => |vid| {
            const v = az.pool.getVarDecl(vid);
            return v.init_expr != NO_NODE && exprUsesInstanceState(az, v.init_expr, inst_names, shadowed)?;
        },
        .TryCatch => |tid| {
            const tc = az.pool.getTryCatch(tid);
            if (blockUsesInstanceState(az, tc.try_block, inst_names, shadowed)?) return true;
            return tc.catch_body != NO_NODE && stmtUsesInstanceState(az, tc.catch_body, inst_names, shadowed)?;
        },
        else => return false,
    }
}

fn exprUsesInstanceState(az: *Analyzer, expr_id: ExprId, inst_names: &ManagedStringMap<u8>, shadowed: &ManagedStringMap<u8>): RaiiColError!bool {
    if (expr_id == NO_NODE) return false;
    switch (az.pool.getExpr(expr_id)) {
        .Ident => |id| {
            const nm = az.pool.identText(az.source, id);
            return std.mem.eql(u8, nm, "_") || std.mem.eql(u8, nm, "this") || std.mem.eql(u8, nm, "self")
                || (!shadowed.contains(nm) && inst_names.contains(nm));
        },
        .Member => |mid| return exprUsesInstanceState(az, az.pool.getMemberExpr(mid).obj, inst_names, shadowed),
        .OptMember => |mid| return exprUsesInstanceState(az, az.pool.getMemberExpr(mid).obj, inst_names, shadowed),
        .Call => |c| return callUsesInstanceState(az, c, inst_names, shadowed),
        .New => |c| return callUsesInstanceState(az, c, inst_names, shadowed),
        .OptCall => |c| return callUsesInstanceState(az, c, inst_names, shadowed),
        .Bin => |b| return exprUsesInstanceState(az, b.left, inst_names, shadowed)? || exprUsesInstanceState(az, b.right, inst_names, shadowed)?,
        .NullCoalesce => |nc| return exprUsesInstanceState(az, nc.left, inst_names, shadowed)? || exprUsesInstanceState(az, nc.right, inst_names, shadowed)?,
        .Index => |idx| return exprUsesInstanceState(az, idx.obj, inst_names, shadowed)? || exprUsesInstanceState(az, idx.index, inst_names, shadowed)?,
        .Slice => |sl| {
            return exprUsesInstanceState(az, sl.obj, inst_names, shadowed)?
                || exprUsesInstanceState(az, sl.start, inst_names, shadowed)?
                || exprUsesInstanceState(az, sl.end, inst_names, shadowed)?;
        },
        .Array => |r| return exprListUsesInstanceState(az, r, inst_names, shadowed),
        .ArrayRepeat => |rep| return exprUsesInstanceState(az, rep.val, inst_names, shadowed)? || exprUsesInstanceState(az, rep.count, inst_names, shadowed)?,
        .Object => |r| return objFieldsUseInstanceState(az, r, inst_names, shadowed),
        .Dict => |r| return objFieldsUseInstanceState(az, r, inst_names, shadowed),
        .If => |iid| {
            const ie = az.pool.getIfExpr(iid);
            if (exprUsesInstanceState(az, ie.cond, inst_names, shadowed)?) return true;
            let inner = cloneStringSet(az.alloc, shadowed)?;
            if (cap := ie.capture) inner.put(az.pool.identText(az.source, cap), 1)?;
            if (exprUsesInstanceState(az, ie.cons, inst_names, &inner)?) return true;
            return exprUsesInstanceState(az, ie.alt, inst_names, shadowed);
        },
        .Unsafe => |b| return blockUsesInstanceState(az, b, inst_names, shadowed),
        .Comptime => |b| return blockUsesInstanceState(az, b, inst_names, shadowed),
        .Arena => |b| return blockUsesInstanceState(az, b, inst_names, shadowed),
        .LabeledBlock => |lbid| return blockUsesInstanceState(az, az.pool.getLabeledBlock(lbid).block, inst_names, shadowed),
        .Arrow => |aid| {
            const ar = az.pool.getArrowExpr(aid);
            let inner = cloneStringSet(az.alloc, shadowed)?;
            const pids = az.pool.getIdSlice(ar.params);
            let i: usize = 0;
            while (i < pids.len) : (i += 1) { collectPatternIdents(az, pids[i], &inner)?; }
            return switch (ar.body) {
                .Expr => |e| exprUsesInstanceState(az, e, inst_names, &inner),
                .Block => |b| blockUsesInstanceState(az, b, inst_names, &inner),
            };
        },
        .Range => |r| return exprUsesInstanceState(az, r.start, inst_names, shadowed)? || exprUsesInstanceState(az, r.end, inst_names, shadowed)?,
        .Cast => |c| return exprUsesInstanceState(az, c.expr, inst_names, shadowed),
        .Deref => |e| return exprUsesInstanceState(az, e, inst_names, shadowed),
        .Unwrap => |e| return exprUsesInstanceState(az, e, inst_names, shadowed),
        .BitNot => |e| return exprUsesInstanceState(az, e, inst_names, shadowed),
        .Neg => |e| return exprUsesInstanceState(az, e, inst_names, shadowed),
        .Question => |e| return exprUsesInstanceState(az, e, inst_names, shadowed),
        .ErrWrap => |e| return exprUsesInstanceState(az, e, inst_names, shadowed),
        .BoxNew => |e| return exprUsesInstanceState(az, e, inst_names, shadowed),
        .Downcast => |did| return exprUsesInstanceState(az, az.pool.getDowncastExpr(did).obj, inst_names, shadowed),
        .Await => |e| return exprUsesInstanceState(az, e, inst_names, shadowed),
        .Move => |e| return exprUsesInstanceState(az, e, inst_names, shadowed),
        .Borrow => |b| return exprUsesInstanceState(az, b.expr, inst_names, shadowed),
        .ComptimeExpr => |e| return exprUsesInstanceState(az, e, inst_names, shadowed),
        .ReflectOf => |ro| return exprUsesInstanceState(az, ro.expr, inst_names, shadowed),
        .QuestionFallback => |qf| return exprUsesInstanceState(az, qf.expr, inst_names, shadowed)? || exprUsesInstanceState(az, qf.fallback, inst_names, shadowed)?,
        .Catch => |cid| {
            const ce = az.pool.getCatchExpr(cid);
            return exprUsesInstanceState(az, ce.expr, inst_names, shadowed)? || stmtUsesInstanceState(az, ce.body, inst_names, shadowed)?;
        },
        .Builtin => |b| return exprListUsesInstanceState(az, b.args, inst_names, shadowed),
        .Return => |r| return exprUsesInstanceState(az, r.value, inst_names, shadowed),
        .Break => |br| return exprUsesInstanceState(az, br.value, inst_names, shadowed),
        .LabeledBreak => |lbid| return exprUsesInstanceState(az, az.pool.getLabeledBreak(lbid).value, inst_names, shadowed),
        else => return false,
    }
}

fn callUsesInstanceState(az: *Analyzer, c: CallExpr, inst_names: &ManagedStringMap<u8>, shadowed: &ManagedStringMap<u8>): RaiiColError!bool {
    if (exprUsesInstanceState(az, c.callee, inst_names, shadowed)?) return true;
    return exprListUsesInstanceState(az, c.args, inst_names, shadowed);
}

fn exprListUsesInstanceState(az: *Analyzer, range: IdRange, inst_names: &ManagedStringMap<u8>, shadowed: &ManagedStringMap<u8>): RaiiColError!bool {
    const ids = az.pool.getIdSlice(range);
    let i: usize = 0;
    while (i < ids.len) : (i += 1) {
        if (exprUsesInstanceState(az, ids[i], inst_names, shadowed)?) return true;
    }
    return false;
}

fn objFieldsUseInstanceState(az: *Analyzer, range: IdRange, inst_names: &ManagedStringMap<u8>, shadowed: &ManagedStringMap<u8>): RaiiColError!bool {
    const ids = az.pool.getIdSlice(range);
    let i: usize = 0;
    while (i < ids.len) : (i += 1) {
        if (exprUsesInstanceState(az, az.pool.getObjectField(ids[i]).val, inst_names, shadowed)?) return true;
    }
    return false;
}
