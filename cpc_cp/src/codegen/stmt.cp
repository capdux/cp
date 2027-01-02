// cpc_cp/src/codegen/stmt.cp
// Primary statement & block emission (`emitStmt`, `emitBlock`, `emitVarDecl`),
// assignment checking/lowering, `return` (with dangling-ref & RAII move-flag checks),
// `block`/`unsafe`/`arena`/`comptime`/`defer`/`errdefer`/`match`/`fuzz`.
// Source parity: `cpc/src/codegen/stmt.rs`.

import std from "std";
import { OwnedBytes, RaiiColError } from "cap:col";
import { NO_NODE } from "../span.cp";
import {
    IdRange, BlockStmt, StmtId, VarDeclId, ReturnStmt,
    TypeId, TypeNode, ExprId, Expr, Lit, BinaryOp,
} from "../ast.cp";
import { ReceiverMode } from "./prelude.cp";
import { Codegen, CgFuzzTarget } from "./state.cp";
import { lowerStructBody } from "./zig_escape.cp";
import {
    isClassField, isStaticClassField, isErrorSetName,
    isNativeErrorUnionErr, mapErrorType, isRawPtrOrBorrowType,
} from "./types_meta.cp";
import { inferCpType } from "./types_infer.cp";
import { emitMoveDropFlag, extractRaiiMoveSource, isBuiltinTypeName } from "./borrow_raii.cp";
import {
    checkAssignmentMutationAllowed, checkActiveBorrowsBeforeMove, extractExprBorrowInfo,
} from "./borrow_check.cp";
import { emitExprToOwned } from "./expr/mod.cp";
import { emitSwitch } from "./pattern.cp";
import {
    emitVarDeclImpl, emitExprWithExpectedTuple, emitExprWithExpectedFixedArray,
    shouldLowerBareDotReturnAsError, tryEmitSelfValueReturn,
} from "./stmt_var.cp";
import {
    emitIfStmt, emitWhileStmt, emitForStmt, emitTryCatchStmt, emitLocalFuncStmt,
} from "./stmt_loop.cp";

// ============================================================================
// Block Return / Exit Static Predicates
// ============================================================================

pub fn blockReturnsValue(cg: *Codegen, body_r: IdRange): bool {
    const sids = cg.pool.getIdSlice(body_r);
    let i: usize = 0;
    while (i < sids.len) : (i += 1) {
        switch (cg.pool.getStmt(sids[i])) {
            .Return => |r| {
                if (r.arg != NO_NODE) return true;
            },
            .If => |iid| {
                const ifs = cg.pool.getIfStmt(iid);
                if (stmtReturnsValue(cg, ifs.cons)) return true;
                if (ifs.alt != NO_NODE && stmtReturnsValue(cg, ifs.alt)) return true;
            },
            .Block => |b| {
                if (blockReturnsValue(cg, b.body)) return true;
            },
            else => {},
        }
    }
    return false;
}

fn stmtReturnsValue(cg: *Codegen, sid: StmtId): bool {
    if (sid == NO_NODE) return false;
    switch (cg.pool.getStmt(sid)) {
        .Block => |b| return blockReturnsValue(cg, b.body),
        .Return => |r| return r.arg != NO_NODE,
        else => return false,
    }
}

pub fn stmtAlwaysExits(cg: *Codegen, sid: StmtId): bool {
    if (sid == NO_NODE) return false;
    switch (cg.pool.getStmt(sid)) {
        .Return, .Break, .Continue => return true,
        .Block => |b| return blockLastAlwaysExits(cg, b.body),
        .UnsafeBlock => |b| return blockLastAlwaysExits(cg, b.body),
        .ArenaBlock => |b| return blockLastAlwaysExits(cg, b.body),
        else => return false,
    }
}

fn blockLastAlwaysExits(cg: *Codegen, body_r: IdRange): bool {
    const sids = cg.pool.getIdSlice(body_r);
    if (sids.len == 0) return false;
    return stmtAlwaysExits(cg, sids[sids.len - 1]);
}

// ============================================================================
// Required Public Cross-Module Contract Entry Points
// ============================================================================

pub fn emitVarDecl(cg: *Codegen, vd_id: VarDeclId): RaiiColError!void {
    return emitVarDeclImpl(cg, vd_id);
}

pub fn emitBlock(cg: *Codegen, block: BlockStmt): RaiiColError!void {
    cg.pushScope()?;
    if (!cg.is_state_machine) {
        cg.writeToCase("{")?;
        cg.indent();
    }
    let i: usize = 0;
    while (i < block.body.len) : (i += 1) {
        const st_id = cg.pool.getIdSlice(block.body)[i];
        emitStmt(cg, st_id)?;
    }
    if (!cg.is_state_machine) {
        cg.dedent();
        cg.writeToCase("}")?;
    }
    cg.popScope();
}

pub fn emitStmt(cg: *Codegen, stmt_id: StmtId): RaiiColError!void {
    if (stmt_id == NO_NODE) return;
    cg.current_stmt_idx += 1;
    const sp = cg.pool.stmtSpan(stmt_id);
    if (sp.start != 0 || sp.end != 0) {
        cg.current_stmt_span = sp;
    }
    cg.recordSourceLocation(sp)?;

    switch (cg.pool.getStmt(stmt_id)) {
        .Var => |vd_id| emitVarDeclImpl(cg, vd_id)?,
        .Expr => |eid| emitExprStmt(cg, eid)?,
        .Return => |ret| emitReturnStmt(cg, ret)?,
        .Break => cg.writeToCase("break;")?,
        .Continue => cg.writeToCase("continue;")?,
        .If => |if_id| emitIfStmt(cg, if_id)?,
        .While => |w_id| emitWhileStmt(cg, w_id)?,
        .For => |f_id| emitForStmt(cg, f_id)?,
        .Match => |mid| {
            let sw = OwnedBytes.init(cg.alloc);
            emitSwitch(cg, mid, false, &sw)?;
            cg.writeToCase(sw.asSlice())?;
        },
        .Block => |b| emitBlock(cg, b)?,
        .UnsafeBlock => |b| emitBlock(cg, b)?,
        .ArenaBlock => |b| emitArenaBlock(cg, b)?,
        .ComptimeBlock => |b| emitComptimeBlock(cg, b)?,
        .Defer => |inner| emitDeferStmt(cg, inner, false)?,
        .ErrDefer => |inner| emitDeferStmt(cg, inner, true)?,
        .TryCatch => |tc_id| emitTryCatchStmt(cg, tc_id)?,
        .Func => |fn_id| emitLocalFuncStmt(cg, fn_id)?,
        .Fuzz => |fz_id| emitFuzzStmt(cg, fz_id)?,
        .Spawn => |sp_id| {
            let sp_expr = cg.pool.pushExpr(Expr{ Spawn: sp_id })?;
            const code = emitExprToOwned(cg, sp_expr)?;
            let line = OwnedBytes.init(cg.alloc);
            line.appendFmt("_ = {s};", .{code.asSlice()})?;
            cg.writeToCase(line.asSlice())?;
        },
    }
}

// ============================================================================
// Expression Statements, Assignments, Blocks, Defer & Return
// ============================================================================

fn emitExprStmt(cg: *Codegen, expr_id: ExprId): RaiiColError!void {
    if (expr_id == NO_NODE) return;
    switch (cg.pool.getExpr(expr_id)) {
        .Bin => |bin| {
            if (bin.op == BinaryOp.Assign) {
                emitAssignStmt(cg, bin.left, bin.right)?;
                return;
            }
            if (bin.op == BinaryOp.LogicalOr && bin.right != NO_NODE) {
                switch (cg.pool.getExpr(bin.right)) {
                    .Continue => {
                        const l = emitExprToOwned(cg, bin.left)?;
                        let line = OwnedBytes.init(cg.alloc);
                        line.appendFmt("if (!({s})) continue;", .{l.asSlice()})?;
                        cg.writeToCase(line.asSlice())?;
                        return;
                    },
                    .Break => |sp| {
                        const l = emitExprToOwned(cg, bin.left)?;
                        let line = OwnedBytes.init(cg.alloc);
                        if (sp.value != NO_NODE) {
                            const vc = emitExprToOwned(cg, sp.value)?;
                            line.appendFmt("if (!({s})) break {s};", .{ l.asSlice(), vc.asSlice() })?;
                        } else {
                            line.appendFmt("if (!({s})) break;", .{l.asSlice()})?;
                        }
                        cg.writeToCase(line.asSlice())?;
                        return;
                    },
                    .Return => |sp| {
                        const l = emitExprToOwned(cg, bin.left)?;
                        let line = OwnedBytes.init(cg.alloc);
                        if (sp.value != NO_NODE) {
                            const vc = emitExprToOwned(cg, sp.value)?;
                            line.appendFmt("if (!({s})) {{ return {s}; }}", .{ l.asSlice(), vc.asSlice() })?;
                        } else {
                            line.appendFmt("if (!({s})) {{ return; }}", .{l.asSlice()})?;
                        }
                        cg.writeToCase(line.asSlice())?;
                        return;
                    },
                    else => {},
                }
            }
        },
        .Match => |mid| {
            let sw = OwnedBytes.init(cg.alloc);
            emitSwitch(cg, mid, false, &sw)?;
            cg.writeToCase(sw.asSlice())?;
            return;
        },
        .Zig => |z| {
            const lowered = lowerStructBody(cg.alloc, cg.astStrText(z.code))?;
            cg.writeToCase(lowered.asSlice())?;
            return;
        },
        .LabeledBreak => |lbid| {
            const lb = cg.pool.getLabeledBreak(lbid);
            let line = OwnedBytes.init(cg.alloc);
            if (lb.value != NO_NODE) {
                const vc = emitExprToOwned(cg, lb.value)?;
                line.appendFmt("break :{s} {s};", .{ cg.astIdentText(lb.label), vc.asSlice() })?;
            } else {
                line.appendFmt("break :{s};", .{cg.astIdentText(lb.label)})?;
            }
            cg.writeToCase(line.asSlice())?;
            return;
        },
        .LabeledContinue => |lcid| {
            const lc = cg.pool.getLabeledContinue(lcid);
            let line = OwnedBytes.init(cg.alloc);
            line.appendFmt("continue :{s};", .{cg.astIdentText(lc.label)})?;
            cg.writeToCase(line.asSlice())?;
            return;
        },
        .Break => |sp| {
            let line = OwnedBytes.init(cg.alloc);
            if (sp.value != NO_NODE) {
                const vc = emitExprToOwned(cg, sp.value)?;
                if (!cg.current_block_label.isEmpty()) {
                    line.appendFmt("break :{s} {s};", .{ cg.strSlice(cg.current_block_label), vc.asSlice() })?;
                } else {
                    line.appendFmt("break {s};", .{vc.asSlice()})?;
                }
            } else {
                if (!cg.current_block_label.isEmpty()) {
                    line.appendFmt("break :{s};", .{cg.strSlice(cg.current_block_label)})?;
                } else {
                    line.appendSlice("break;")?;
                }
            }
            cg.writeToCase(line.asSlice())?;
            return;
        },
        else => {},
    }

    const e = emitExprToOwned(cg, expr_id)?;
    let line = OwnedBytes.init(cg.alloc);
    if (std.mem.startsWith(u8, e.asSlice(), "@branchHint")) {
        line.appendFmt("{s};", .{e.asSlice()})?;
    } else {
        line.appendFmt("_ = {s};", .{e.asSlice()})?;
    }
    cg.writeToCase(line.asSlice())?;
}

fn emitAssignStmt(cg: *Codegen, lhs_id: ExprId, rhs_id: ExprId): RaiiColError!void {
    if (lhs_id == NO_NODE || rhs_id == NO_NODE) return;

    // 1. Validate LHS mutability & loop-borrow locks
    switch (cg.pool.getExpr(lhs_id)) {
        .Member => |mid| {
            const mem = cg.pool.getMemberExpr(mid);
            let desc = OwnedBytes.init(cg.alloc);
            desc.appendFmt("field assignment '.{s} ='", .{cg.astIdentText(mem.prop)})?;
            checkAssignmentMutationAllowed(cg, mem.obj, desc.asSlice())?;
        },
        .Deref => |inner| checkAssignmentMutationAllowed(cg, inner, "dereference assignment '.* ='")?,
        .Index => |idx| checkAssignmentMutationAllowed(cg, idx.obj, "index assignment '[] ='")?,
        .Ident => |lid| {
            const lsym = cg.astIdentText(lid);
            if (!std.mem.eql(u8, lsym, "_")) {
                if (cg.const_vars.contains(lsym)) {
                    let msg = OwnedBytes.init(cg.alloc);
                    msg.appendFmt("Cannot assign to 'const' variable '{s}' (declare with 'let' to allow mutation)", .{lsym})?;
                    cg.reportErrorAt(lid.span, msg.asSlice())?;
                } else if (cg.current_fn_params.contains(lsym) && !cg.mutable_fn_params.contains(lsym)) {
                    let msg = OwnedBytes.init(cg.alloc);
                    msg.appendFmt("Cannot mutate read-only parameter '{s}'", .{lsym})?;
                    cg.reportErrorAt(lid.span, msg.asSlice())?;
                } else if (cg.loop_borrowed_containers.contains(lsym)) {
                    let msg = OwnedBytes.init(cg.alloc);
                    msg.appendFmt("Cannot reassign container '{s}' while iterating over it", .{lsym})?;
                    cg.reportErrorAt(lid.span, msg.asSlice())?;
                } else if (isClassField(cg, lsym) && cg.current_receiver_mode == ReceiverMode.ReadOnly) {
                    let msg = OwnedBytes.init(cg.alloc);
                    msg.appendFmt("Cannot mutate field '{s}' in a read-only method (add '*_' as first parameter)", .{lsym})?;
                    cg.reportErrorAt(lid.span, msg.asSlice())?;
                }
                * = cg.uninitialized_vars.remove(lsym);
                * = cg.moved_vars.remove(lsym);
            }
        },
        else => {},
    }

    // 2. Check RHS borrow lifetime escape to outer scope
    const binfo = extractExprBorrowInfo(cg, rhs_id)?;
    switch (cg.pool.getExpr(lhs_id)) {
        .Ident => |lid| {
            const lsym = cg.astIdentText(lid);
            const lhs_depth = cg.var_scope_depth.get(lsym) orelse 1;
            let si: usize = 0;
            while (si < binfo.sources.len) : (si += 1) {
                const src = cg.strSlice(binfo.sources.items[si].root);
                if (cg.globals.contains(src)
                    || cg.global_var_types.contains(src)
                    || isStaticClassField(cg, src)
                    || (!cg.locals.contains(src) && !cg.var_scope_depth.contains(src)))
                {
                    continue;
                }
                const src_vty = cg.getVarType(src);
                let src_is_ptr = src_vty != NO_NODE && isRawPtrOrBorrowType(cg, src_vty);
                if (!src_is_ptr) {
                    if (zts := cg.getLocalZigType(src)) {
                        if ((zts.len > 0 && zts[0] == '*') || std.mem.startsWith(u8, zts, "?*")) {
                            src_is_ptr = true;
                        }
                    }
                }
                if (src_is_ptr) continue;
                const src_depth = cg.var_scope_depth.get(src) orelse 1;
                if (src_depth > lhs_depth) {
                    let msg = OwnedBytes.init(cg.alloc);
                    msg.appendFmt(
                        "Cannot assign reference borrowing '{s}' to outer variable '{s}' (does not live long enough)",
                        .{ src, lsym },
                    )?;
                    cg.reportErrorAt(lid.span, msg.asSlice())?;
                }
            }
        },
        else => {},
    }

    // 3. Emit LHS & RHS
    const is_null_rhs = switch (cg.pool.getExpr(rhs_id)) {
        .Lit => |lit| switch (lit) {
            .Null => true,
            else => false,
        },
        .Ident => |rid| std.mem.eql(u8, cg.astIdentText(rid), "null"),
        else => false,
    };
    const saved_exp_arr = cg.expected_array_elem_type;
    const lhs_ty = inferCpType(cg, lhs_id)?;
    if (lhs_ty != NO_NODE) {
        switch (cg.pool.getType(lhs_ty)) {
            .FixedArray => |fa| { cg.expected_array_elem_type = fa.elem; },
            else => {},
        }
    }
    const r = emitExprToOwned(cg, rhs_id)?;
    cg.expected_array_elem_type = saved_exp_arr;
    let was_narrowed = false;
    let narrow_sym_buf = OwnedBytes.init(cg.alloc);
    switch (cg.pool.getExpr(lhs_id)) {
        .Ident => |lid| {
            const lsym = cg.astIdentText(lid);
            if (!std.mem.eql(u8, lsym, "_") && cg.narrowed_null_vars.contains(lsym)) {
                * = cg.narrowed_null_vars.remove(lsym);
                was_narrowed = true;
                narrow_sym_buf.appendSlice(lsym)?;
            }
        },
        else => {},
    }
    const saved_lval = cg.in_lvalue;
    cg.in_lvalue = true;
    const l = emitExprToOwned(cg, lhs_id)?;
    cg.in_lvalue = saved_lval;
    if (was_narrowed && !is_null_rhs) {
        cg.narrowed_null_vars.put(narrow_sym_buf.asSlice(), 1)?;
    }

    let is_discard = false;
    switch (cg.pool.getExpr(lhs_id)) {
        .Ident => |lid| {
            is_discard = std.mem.eql(u8, cg.astIdentText(lid), "_");
        },
        else => {},
    }

    let line = OwnedBytes.init(cg.alloc);
    if (is_discard) {
        let emitted_ref = false;
        switch (cg.pool.getExpr(rhs_id)) {
            .Ident => |rid| {
                const rsym = cg.astIdentText(rid);
                if (std.mem.eql(u8, rsym, "_") || std.mem.eql(u8, rsym, "this")) {
                    if (cg.is_class_method) {
                        line.appendFmt("_ = {s};", .{r.asSlice()})?;
                    } else if (std.mem.eql(u8, rsym, "this")) {
                        line.appendFmt("_ = &{s};", .{r.asSlice()})?;
                    }
                    emitted_ref = true;
                } else {
                    line.appendFmt("_ = &{s};", .{r.asSlice()})?;
                    emitted_ref = true;
                }
            },
            else => {},
        }
        if (!emitted_ref) {
            line.appendFmt("_ = {s};", .{r.asSlice()})?;
        }
    } else {
        line.appendFmt("{s} = {s};", .{ l.asSlice(), r.asSlice() })?;
    }
    cg.writeToCase(line.asSlice())?;

    // 4. Disarm moved RAII source drop flag on ownership transfer
    if (!is_discard) {
        if (src_sym := extractRaiiMoveSource(cg, rhs_id)) {
            const is_id_borrow = cg.mut_borrow_loop_vars.contains(src_sym)
                || (cg.current_fn_params.contains(src_sym) && !cg.move_fn_params.contains(src_sym));
            if (!is_id_borrow && cg.locals.contains(src_sym)) {
                if (cg.resolveDropFlagVar(src_sym) != null) {
                    checkActiveBorrowsBeforeMove(cg, src_sym)?;
                    cg.markMoved(src_sym)?;
                    emitMoveDropFlag(cg, src_sym)?;
                }
            }
        }
    }
}

fn emitArenaBlock(cg: *Codegen, b: BlockStmt): RaiiColError!void {
    cg.pushScope()?;
    const arena_id = cg.nextTmp();
    let arena_var = OwnedBytes.init(cg.alloc);
    arena_var.appendFmt("__arena_{d}", .{arena_id})?;
    let alloc_var = OwnedBytes.init(cg.alloc);
    alloc_var.appendFmt("__arena_alloc_{d}", .{arena_id})?;

    cg.writeToCase("{")?;
    cg.indent();
    let l1 = OwnedBytes.init(cg.alloc);
    l1.appendFmt("var {s} = std.heap.ArenaAllocator.init(std.heap.page_allocator);", .{arena_var.asSlice()})?;
    cg.writeToCase(l1.asSlice())?;
    let l2 = OwnedBytes.init(cg.alloc);
    l2.appendFmt("defer {s}.deinit();", .{arena_var.asSlice()})?;
    cg.writeToCase(l2.asSlice())?;
    let l3 = OwnedBytes.init(cg.alloc);
    l3.appendFmt("const {s} = {s}.allocator(); _ = &{s};", .{ alloc_var.asSlice(), arena_var.asSlice(), alloc_var.asSlice() })?;
    cg.writeToCase(l3.asSlice())?;

    cg.arena_allocator_stack.push(cg.internStr(alloc_var.asSlice())?)?;
    let i: usize = 0;
    while (i < b.body.len) : (i += 1) {
        const st_id = cg.pool.getIdSlice(b.body)[i];
        emitStmt(cg, st_id)?;
    }
    if (cg.arena_allocator_stack.len > 0) cg.arena_allocator_stack.len -= 1;
    cg.dedent();
    cg.writeToCase("}")?;
    cg.popScope();
}

fn emitComptimeBlock(cg: *Codegen, b: BlockStmt): RaiiColError!void {
    let saved_case = OwnedBytes.fromSlice(cg.alloc, cg.current_case_content.asSlice())?;
    const saved_sm = cg.is_state_machine;
    const saved_ct = cg.is_comptime;
    cg.is_state_machine = false;
    cg.is_comptime = true;
    cg.current_case_content.clear();
    let i: usize = 0;
    while (i < b.body.len) : (i += 1) {
        const st_id = cg.pool.getIdSlice(b.body)[i];
        emitStmt(cg, st_id)?;
    }
    let body_copy = OwnedBytes.fromSlice(cg.alloc, cg.current_case_content.asSlice())?;
    cg.current_case_content.clear();
    cg.current_case_content.pushStr(saved_case.asSlice())?;
    cg.is_state_machine = saved_sm;
    cg.is_comptime = saved_ct;
    let out = OwnedBytes.init(cg.alloc);
    out.appendFmt("comptime {{\n{s}\n}}", .{body_copy.asSlice()})?;
    cg.writeToCase(out.asSlice())?;
}

fn emitDeferStmt(cg: *Codegen, inner: StmtId, is_errdefer: bool): RaiiColError!void {
    cg.pushScope()?;
    cg.writeToCase(if (is_errdefer) "errdefer {" else "defer {")?;
    emitStmt(cg, inner)?;
    cg.writeToCase("}")?;
    cg.popScope();
}

fn emitFuzzStmt(cg: *Codegen, fz_id: u32): RaiiColError!void {
    const f = cg.pool.getFuzz(fz_id);
    const fname = cg.astStrText(f.name);
    const pname = cg.astStrText(f.param_name);
    let saved_case = OwnedBytes.fromSlice(cg.alloc, cg.current_case_content.asSlice())?;
    cg.current_case_content.clear();
    let i: usize = 0;
    while (i < f.body.body.len) : (i += 1) {
        const st_id = cg.pool.getIdSlice(f.body.body)[i];
        emitStmt(cg, st_id)?;
    }
    const body_s = cg.internStr(cg.current_case_content.asSlice())?;
    cg.current_case_content.clear();
    cg.current_case_content.pushStr(saved_case.asSlice())?;
    cg.fuzz_targets.push(CgFuzzTarget{
        name: cg.internStr(fname)?,
        param_ty: cg.internStr(pname)?,
        body: body_s,
    })?;
}

// ============================================================================
// `return` Statement Emission (Dangling-Ref, RAII Move-Flag & Result Wrapping)
// ============================================================================

fn emitReturnStmt(cg: *Codegen, ret: ReturnStmt): RaiiColError!void {
    if (!cg.inline_closure_blk.isEmpty()) {
        let line = OwnedBytes.init(cg.alloc);
        if (ret.arg != NO_NODE) {
            const e = emitExprToOwned(cg, ret.arg)?;
            line.appendFmt("break :{s} {s};", .{ cg.strSlice(cg.inline_closure_blk), e.asSlice() })?;
        } else {
            line.appendFmt("break :{s} {{}};", .{cg.strSlice(cg.inline_closure_blk)})?;
        }
        cg.writeToCase(line.asSlice())?;
        return;
    }

    if (ret.arg == NO_NODE) {
        if (cg.current_fn_ret_ty != NO_NODE) {
            switch (cg.pool.getType(cg.current_fn_ret_ty)) {
                .ResultType => |rt| {
                    const ok_void = rt.ok_ty != NO_NODE && switch (cg.pool.getType(rt.ok_ty)) {
                        .Void => true,
                        else => false,
                    };
                    if (!isNativeErrorUnionErr(cg, rt.err_ty)? && ok_void) {
                        cg.writeToCase("return .{ .ok = {} };")?;
                        return;
                    }
                },
                else => {},
            }
        }
        if (cg.is_main) {
            cg.writeToCase("return;")?;
        } else if (cg.is_beam_mode && cg.is_state_machine) {
            cg.writeToCase("return beam.Beam.makeAtom(ctx.self.env.?, \"ok\");")?;
        } else if (cg.current_fn_is_async) {
            cg.writeToCase("if (ctx._parent_fn) |pfn| { schedule(pfn, ctx._parent.?); } return;")?;
        } else {
            cg.writeToCase("return;")?;
        }
        return;
    }

    const arg_id = ret.arg;

    // 1. Dangling local reference return guard
    const binfo = extractExprBorrowInfo(cg, arg_id)?;
    let bi: usize = 0;
    while (bi < binfo.sources.len) : (bi += 1) {
        const src = cg.strSlice(binfo.sources.items[bi].root);
        if (cg.local_trampolines.contains(src)
            || cg.globals.contains(src)
            || cg.global_var_types.contains(src)
            || isStaticClassField(cg, src)
            || (!cg.locals.contains(src)
                && (cg.class_defs.contains(src)
                    || cg.enum_defs.contains(src)
                    || cg.type_aliases.contains(src)
                    || cg.fn_sigs.contains(src)
                    || isBuiltinTypeName(src))))
        {
            continue;
        }
        if (!cg.current_fn_params.contains(src)) {
            const src_vty = cg.getVarType(src);
            let src_is_ptr = src_vty != NO_NODE && isRawPtrOrBorrowType(cg, src_vty);
            if (!src_is_ptr) {
                if (zts := cg.getLocalZigType(src)) {
                    if ((zts.len > 0 && zts[0] == '*') || std.mem.startsWith(u8, zts, "?*")) {
                        src_is_ptr = true;
                    }
                }
            }
            if (src_is_ptr) continue;
            let msg = OwnedBytes.init(cg.alloc);
            if (binfo.is_ref_struct) {
                msg.appendFmt("Cannot return stack-bound ref struct borrowing local variable '{s}'", .{src})?;
            } else {
                msg.appendFmt("Cannot return reference to local variable '{s}'", .{src})?;
            }
            cg.reportErrorAt(ret.span, msg.asSlice())?;
        }
    }

    // 2. Disarm RAII drop flag when returning an owned local / move param / move receiver
    if (ret_sym := extractRaiiMoveSource(cg, arg_id)) {
        if ((std.mem.eql(u8, ret_sym, "this") || std.mem.eql(u8, ret_sym, "_"))
            && cg.current_receiver_mode == ReceiverMode.Move)
        {
            if (!cg.is_state_machine) cg.writeToCase("__self_moved = true;")?;
        } else if (cg.move_fn_params.contains(ret_sym)) {
            checkActiveBorrowsBeforeMove(cg, ret_sym)?;
            if (!cg.is_state_machine) {
                let fl = OwnedBytes.init(cg.alloc);
                fl.appendFmt("__{s}_moved = true;", .{ret_sym})?;
                cg.writeToCase(fl.asSlice())?;
            }
        } else if (!cg.current_fn_params.contains(ret_sym) && cg.resolveDropFlagVar(ret_sym) != null) {
            checkActiveBorrowsBeforeMove(cg, ret_sym)?;
            emitMoveDropFlag(cg, ret_sym)?;
        }
    }

    // 3. ResultType / Native ErrorUnion return handling
    if (cg.current_fn_ret_ty != NO_NODE) {
        switch (cg.pool.getType(cg.current_fn_ret_ty)) {
            .ResultType => |rt| {
                const is_native = isNativeErrorUnionErr(cg, rt.err_ty)?;
                if (is_native) {
                    switch (cg.pool.getExpr(arg_id)) {
                        .Member => |mid| {
                            const mem = cg.pool.getMemberExpr(mid);
                            if (mem.obj != NO_NODE) {
                                switch (cg.pool.getExpr(mem.obj)) {
                                    .Ident => |oid| {
                                        if (isErrorSetName(cg, cg.astIdentText(oid))) {
                                            let l = OwnedBytes.init(cg.alloc);
                                            l.appendFmt("return error.{s};", .{cg.astIdentText(mem.prop)})?;
                                            cg.writeToCase(l.asSlice())?;
                                            return;
                                        }
                                    },
                                    else => {},
                                }
                            }
                        },
                        .EnumInit => |eiid| {
                            const ei = cg.pool.getEnumInit(eiid);
                            const vname = cg.astIdentText(ei.variant_name);
                            if (cg.astIdentText(ei.enum_name).len == 0
                                && vname.len > 0
                                && ei.fields == null
                                && ei.tuple_args == null
                                && shouldLowerBareDotReturnAsError(cg, vname, rt.ok_ty, rt.err_ty))
                            {
                                let l = OwnedBytes.init(cg.alloc);
                                l.appendFmt("return error.{s};", .{vname})?;
                                cg.writeToCase(l.asSlice())?;
                                return;
                            }
                        },
                        else => {},
                    }
                } else {
                    let target_err = OwnedBytes.init(cg.alloc);
                    mapErrorType(cg, rt.err_ty, &target_err)?;
                    switch (cg.pool.getExpr(arg_id)) {
                        .ErrWrap => |inner| {
                            const ev = emitExprToOwned(cg, inner)?;
                            let l = OwnedBytes.init(cg.alloc);
                            l.appendFmt("return .{{ .err = cp_convert_err({s}, {s}) }};", .{ target_err.asSlice(), ev.asSlice() })?;
                            cg.writeToCase(l.asSlice())?;
                            return;
                        },
                        .Member => |mid| {
                            const mem = cg.pool.getMemberExpr(mid);
                            if (mem.obj != NO_NODE) {
                                switch (cg.pool.getExpr(mem.obj)) {
                                    .Ident => |oid| {
                                        if (isErrorSetName(cg, cg.astIdentText(oid))) {
                                            let l = OwnedBytes.init(cg.alloc);
                                            l.appendFmt("return .{{ .err = cp_convert_err({s}, error.{s}) }};", .{ target_err.asSlice(), cg.astIdentText(mem.prop) })?;
                                            cg.writeToCase(l.asSlice())?;
                                            return;
                                        }
                                    },
                                    else => {},
                                }
                            }
                        },
                        else => {
                            let val_e = OwnedBytes.init(cg.alloc);
                            if (sv := tryEmitSelfValueReturn(cg, arg_id, rt.ok_ty)?) {
                                val_e.appendSlice(sv.asSlice())?;
                            } else if (tl := emitExprWithExpectedTuple(cg, arg_id, rt.ok_ty)?) {
                                val_e.appendSlice(tl.asSlice())?;
                            } else if (fl := emitExprWithExpectedFixedArray(cg, arg_id, rt.ok_ty)?) {
                                val_e.appendSlice(fl.asSlice())?;
                            } else {
                                const ec = emitExprToOwned(cg, arg_id)?;
                                val_e.appendSlice(ec.asSlice())?;
                            }
                            let l = OwnedBytes.init(cg.alloc);
                            l.appendFmt("return .{{ .ok = {s} }};", .{val_e.asSlice()})?;
                            cg.writeToCase(l.asSlice())?;
                            return;
                        },
                    }
                }
            },
            else => {},
        }
    }

    // 4. Standard / async return
    let e = OwnedBytes.init(cg.alloc);
    if (cg.current_fn_ret_ty != NO_NODE) {
        if (sv := tryEmitSelfValueReturn(cg, arg_id, cg.current_fn_ret_ty)?) {
            e.appendSlice(sv.asSlice())?;
        } else if (tl := emitExprWithExpectedTuple(cg, arg_id, cg.current_fn_ret_ty)?) {
            e.appendSlice(tl.asSlice())?;
        } else if (fl := emitExprWithExpectedFixedArray(cg, arg_id, cg.current_fn_ret_ty)?) {
            e.appendSlice(fl.asSlice())?;
        } else {
            const ec = emitExprToOwned(cg, arg_id)?;
            e.appendSlice(ec.asSlice())?;
        }
    } else {
        const ec = emitExprToOwned(cg, arg_id)?;
        e.appendSlice(ec.asSlice())?;
    }

    if (cg.current_fn_is_async) {
        if (cg.is_beam_mode) {
            let l = OwnedBytes.init(cg.alloc);
            l.appendFmt("return {s};", .{e.asSlice()})?;
            cg.writeToCase(l.asSlice())?;
        } else {
            let l = OwnedBytes.init(cg.alloc);
            l.appendFmt(
                "{{ const __cp_ret = {s}; if (ctx._parent) |__cp_p| {{ const base: *BaseContext = @ptrCast(@alignCast(__cp_p)); base.await_result = cp_message_from(__cp_ret); if (ctx._parent_fn) |__cp_pfn| {{ schedule(__cp_pfn, __cp_p); }} }} _ = &__cp_ret; return; }}",
                .{e.asSlice()},
            )?;
            cg.writeToCase(l.asSlice())?;
        }
        return;
    }

    let ret_val = OwnedBytes.init(cg.alloc);
    const is_arrow_ret = arg_id != NO_NODE && switch (cg.pool.getExpr(arg_id)) { .Arrow => true, else => false };
    let is_emitted_lambda = false;
    if (is_arrow_ret) {
        const es = e.asSlice();
        if (es.len > 7 && std.mem.startsWith(u8, es, "lambda_")) {
            is_emitted_lambda = true;
            let li: usize = 7;
            while (li < es.len) : (li += 1) {
                if (es[li] < '0' || es[li] > '9') {
                    is_emitted_lambda = false;
                    break;
                }
            }
        }
    }
    if (is_emitted_lambda) {
        ret_val.appendFmt("@ptrCast(@constCast(&{s}))", .{e.asSlice()})?;
    } else {
        ret_val.appendSlice(e.asSlice())?;
    }
    const trimmed = std.mem.trimEnd(u8, ret_val.asSlice(), " \t\r\n");
    const semi: []const u8 = if (trimmed.len > 0 && trimmed[trimmed.len - 1] == ';') "" else ";";
    let line = OwnedBytes.init(cg.alloc);
    line.appendFmt("return {s}{s}", .{ ret_val.asSlice(), semi })?;
    cg.writeToCase(line.asSlice())?;
}
