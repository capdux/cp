// cpc_cp/src/codegen/stmt_loop.cp
// Control-flow statement emission: `if` / `if (v := expr)`, `while` / `while (v := expr)`,
// `for` (raw, comptime inline, numeric range, iterator `.next()`, borrow/mut-borrow/move),
// `try { ... } catch (e) { ... }`, and local trampoline `fn`.
// Source parity: `cpc/src/codegen/stmt.rs` (`Stmt::If`, `While`, `For`, `TryCatch`, `Func`).

import std from "std";
import { OwnedBytes, ManagedVec, ManagedStringMap, RaiiColError } from "cap:col";
import { NO_NODE } from "../span.cp";
import {
    IdRange, Ident, BlockStmt, StmtId, IfStmtId, WhileStmtId, ForStmtId,
    TryCatchStmtId, FuncId, IterMode, TypeId, TypeNode, ErrorType, BorrowTypeNode,
    ExprId, Expr, Lit, BinaryOp,
} from "../ast.cp";
import { findReferencedVarsInBlock } from "../ast_visitor.cp";
import { Codegen, CgStr, CgTryTarget } from "./state.cp";
import { appendEscapedZigIdent } from "./zig_escape.cp";
import {
    extractNotNullVars, extractIsNullVars, mapErrorType, errorTypeToCpType,
    lookupMethod, buildDropCallSnippet,
} from "./types_meta.cp";
import { mapTypeToOwned, mapTypeToZig } from "./types_map.cp";
import { inferCpType } from "./types_infer.cp";
import {
    captureNeedsRaiiDrop, emitCaptureRaiiDeinitFull, emitMoveDropFlag,
} from "./borrow_raii.cp";
import {
    checkMutationAllowed, checkReadAllowed, checkActiveBorrowsBeforeMove,
} from "./borrow_check.cp";
import { emitExprToOwned } from "./expr/mod.cp";
import { emitStmt, stmtAlwaysExits } from "./stmt.cp";
import { formatCallconvMeta } from "./actor.cp";
import { stmtNeedsStateMachine, emitCurrentCase } from "./actor_cps.cp";

// ============================================================================
// Shared Block/Stmt Emission Helper
// ============================================================================

fn emitStmtOrBlockBody(cg: *Codegen, sid: StmtId): RaiiColError!void {
    if (sid == NO_NODE) return;
    switch (cg.pool.getStmt(sid)) {
        .Block => |b| {
            let i: usize = 0;
            while (i < b.body.len) : (i += 1) {
                const st_id = cg.pool.getIdSlice(b.body)[i];
                emitStmt(cg, st_id)?;
            }
        },
        else => emitStmt(cg, sid)?,
    }
}

fn unwrapCaptureType(cg: *Codegen, raw_ty: TypeId): RaiiColError!TypeId {
    let cur = raw_ty;
    if (cur != NO_NODE) {
        switch (cg.pool.getType(cur)) {
            .BorrowType => |bt| { cur = bt.inner; },
            else => {},
        }
    }
    if (cur == NO_NODE) return cg.pool.pushType(TypeNode.Any);
    switch (cg.pool.getType(cur)) {
        .Optional => |inner| return inner,
        .ErrorUnion => |inner| return inner,
        .ResultType => |rt| return rt.ok_ty,
        else => return cur,
    }
}

// ============================================================================
// `if` / `comptime if` / `if (v := expr)` / `if (*v := expr)`
// ============================================================================

fn resolveCaptureDropFlagOwner(cg: *Codegen, cond_id: ExprId): ([]const u8)? {
    if (cond_id == NO_NODE) return null;
    switch (cg.pool.getExpr(cond_id)) {
        .Ident => |id| return cg.resolveDropFlagVar(cg.astIdentText(id)),
        .Move => |inner| return resolveCaptureDropFlagOwner(cg, inner),
        else => return null,
    }
}

fn appendCpsIndent(buf: *OwnedBytes, level: u32): RaiiColError!void {
    let i: u32 = 0;
    while (i < level) : (i += 1) {
        buf.appendSlice("    ")?;
    }
}

fn caseEndsWithControl(content: []const u8): bool {
    const trimmed = std.mem.trimEnd(u8, content, " \t\r\n");
    return std.mem.endsWith(u8, trimmed, "return;")
        || std.mem.endsWith(u8, trimmed, "continue;")
        || std.mem.endsWith(u8, trimmed, "return");
}

fn emitCpsIfStmt(
    cg: *Codegen,
    if_id: IfStmtId,
    test_s: []const u8,
    not_null_vars: []const CgStr,
    is_null_vars: []const CgStr,
): RaiiColError!void {
    const ifs = cg.pool.getIfStmt(if_id);
    const entry_pc = cg.pc_counter;
    const entry_indent = cg.indent_level;
    const entry_prefix = OwnedBytes.fromSlice(cg.alloc, cg.current_case_content.asSlice())?;
    cg.current_case_content.clear();

    const entry_case_idx = cg.cases.len;
    cg.cases.push(CgStr.empty())?;

    // Emit `then` branch starting at `then_pc`
    cg.pc_counter += 1;
    const then_pc = cg.pc_counter;

    let cap_zig_buf = OwnedBytes.init(cg.alloc);
    let has_cap = false;
    let cap_is_wildcard = false;

    cg.pushScope()?;
    if (cap := ifs.capture) {
        has_cap = true;
        const cap_sym_buf = OwnedBytes.fromSlice(cg.alloc, cg.astIdentText(cap))?;
        const cap_sym = cap_sym_buf.asSlice();
        const raw_test_ty = inferCpType(cg, ifs.cond)?;
        const unwrapped_ty = unwrapCaptureType(cg, raw_test_ty)?;
        if (std.mem.eql(u8, cap_sym, "_")) {
            cap_is_wildcard = true;
            cap_zig_buf.appendByte('_')?;
        } else {
            const zn = cg.resolveLocalZigName(cap_sym)?;
            cap_zig_buf.appendSlice(zn.asSlice())?;
        }
        cg.var_scope_depth.put(cap_sym, cg.current_scope_depth)?;
        if (ifs.is_ptr_capture) {
            cg.mut_borrow_loop_vars.put(cap_sym, 1)?;
        }
        cg.setVarType(cap_sym, unwrapped_ty)?;
    }

    let ni: usize = 0;
    while (ni < not_null_vars.len) : (ni += 1) {
        cg.markNarrowedNull(cg.strSlice(not_null_vars[ni]))?;
    }
    emitStmtOrBlockBody(cg, ifs.cons)?;
    if (cap := ifs.capture) {
        const cap_sym = cg.astIdentText(cap);
        if (ifs.is_ptr_capture) * = cg.mut_borrow_loop_vars.remove(cap_sym);
    }
    cg.popScope();

    let then_needs_join_patch = false;
    let then_end_pc: u32 = cg.pc_counter;
    let then_end_indent: u32 = cg.indent_level;
    let then_end_case_idx: usize = 0;
    let then_end_content = OwnedBytes.init(cg.alloc);

    if (caseEndsWithControl(cg.current_case_content.asSlice())) {
        emitCurrentCase(cg)?;
    } else if (ifs.alt != NO_NODE) {
        then_needs_join_patch = true;
        then_end_pc = cg.pc_counter;
        then_end_indent = cg.indent_level;
        then_end_content.appendSlice(cg.current_case_content.asSlice())?;
        cg.current_case_content.clear();
        then_end_case_idx = cg.cases.len;
        cg.cases.push(CgStr.empty())?;
    } else {
        let jmp = OwnedBytes.init(cg.alloc);
        jmp.appendFmt("ctx.pc = {d}; continue;", .{cg.pc_counter + 1})?;
        cg.writeToCase(jmp.asSlice())?;
        emitCurrentCase(cg)?;
    }

    // Emit optional `else` branch
    let else_pc: u32 = 0;
    if (ifs.alt != NO_NODE) {
        cg.pc_counter += 1;
        else_pc = cg.pc_counter;
        cg.pushScope()?;
        let ii: usize = 0;
        while (ii < is_null_vars.len) : (ii += 1) {
            cg.markNarrowedNull(cg.strSlice(is_null_vars[ii]))?;
        }
        emitStmtOrBlockBody(cg, ifs.alt)?;
        cg.popScope();

        if (!caseEndsWithControl(cg.current_case_content.asSlice())) {
            let jmp = OwnedBytes.init(cg.alloc);
            jmp.appendFmt("ctx.pc = {d}; continue;", .{cg.pc_counter + 1})?;
            cg.writeToCase(jmp.asSlice())?;
        }
        emitCurrentCase(cg)?;
    }

    // Advance to join state for subsequent statements
    cg.pc_counter += 1;
    const join_pc = cg.pc_counter;
    const false_target_pc: u32 = if (ifs.alt != NO_NODE) else_pc else join_pc;

    // Backpatch `entry_pc` case with CPS branch dispatch
    let entry_case = OwnedBytes.init(cg.alloc);
    appendCpsIndent(&entry_case, entry_indent)?;
    entry_case.appendFmt("{d} => {{\n", .{entry_pc})?;
    entry_case.appendSlice(entry_prefix.asSlice())?;
    appendCpsIndent(&entry_case, entry_indent + 1)?;
    if (has_cap) {
        if (cap_is_wildcard) {
            entry_case.appendFmt(
                "if ({s}) |_| {{ ctx.pc = {d}; continue; }} else {{ ctx.pc = {d}; continue; }}\n",
                .{ test_s, then_pc, false_target_pc },
            )?;
        } else {
            const ptr_p: []const u8 = if (ifs.is_ptr_capture) "*" else "";
            entry_case.appendFmt(
                "if ({s}) |{s}{s}| {{ ctx.{s} = {s}; ctx.pc = {d}; continue; }} else {{ ctx.pc = {d}; continue; }}\n",
                .{
                    test_s,
                    ptr_p,
                    cap_zig_buf.asSlice(),
                    cap_zig_buf.asSlice(),
                    cap_zig_buf.asSlice(),
                    then_pc,
                    false_target_pc,
                },
            )?;
        }
    } else {
        entry_case.appendFmt(
            "if ({s}) {{ ctx.pc = {d}; continue; }} else {{ ctx.pc = {d}; continue; }}\n",
            .{ test_s, then_pc, false_target_pc },
        )?;
    }
    appendCpsIndent(&entry_case, entry_indent)?;
    entry_case.appendSlice("},\n")?;
    cg.cases.items[entry_case_idx] = cg.internStr(entry_case.asSlice())?;

    // Backpatch `then` fallthrough case when `else` branch exists
    if (then_needs_join_patch) {
        let then_case = OwnedBytes.init(cg.alloc);
        appendCpsIndent(&then_case, then_end_indent)?;
        then_case.appendFmt("{d} => {{\n", .{then_end_pc})?;
        then_case.appendSlice(then_end_content.asSlice())?;
        appendCpsIndent(&then_case, then_end_indent + 1)?;
        then_case.appendFmt("ctx.pc = {d}; continue;\n", .{join_pc})?;
        appendCpsIndent(&then_case, then_end_indent)?;
        then_case.appendSlice("},\n")?;
        cg.cases.items[then_end_case_idx] = cg.internStr(then_case.asSlice())?;
    }
}

pub fn emitIfStmt(cg: *Codegen, if_id: IfStmtId): RaiiColError!void {
    const ifs = cg.pool.getIfStmt(if_id);
    let not_null_vars = ManagedVec<CgStr>.init(cg.alloc);
    let is_null_vars = ManagedVec<CgStr>.init(cg.alloc);
    extractNotNullVars(cg, ifs.cond, &not_null_vars)?;
    extractIsNullVars(cg, ifs.cond, &is_null_vars)?;

    if (ifs.is_comptime) {
        const test_code = emitExprToOwned(cg, ifs.cond)?;
        let hdr = OwnedBytes.init(cg.alloc);
        hdr.appendFmt("if (comptime {s}) {{", .{test_code.asSlice()})?;
        cg.writeToCase(hdr.asSlice())?;
        cg.indent();
        cg.pushScope()?;
        let ni: usize = 0;
        while (ni < not_null_vars.len) : (ni += 1) {
            cg.markNarrowedNull(cg.strSlice(not_null_vars.items[ni]))?;
        }
        emitStmtOrBlockBody(cg, ifs.cons)?;
        cg.popScope();
        cg.dedent();
        if (ifs.alt != NO_NODE) {
            cg.writeToCase("} else {")?;
            cg.indent();
            cg.pushScope()?;
            let ii: usize = 0;
            while (ii < is_null_vars.len) : (ii += 1) {
                cg.markNarrowedNull(cg.strSlice(is_null_vars.items[ii]))?;
            }
            emitStmtOrBlockBody(cg, ifs.alt)?;
            cg.popScope();
            cg.dedent();
        }
        cg.writeToCase("}")?;
        return;
    }

    const saved_lval = cg.in_lvalue;
    if (ifs.is_ptr_capture) cg.in_lvalue = true;
    const test_code = emitExprToOwned(cg, ifs.cond)?;
    cg.in_lvalue = saved_lval;
    const test_s = test_code.asSlice();

    if (std.mem.eql(u8, test_s, "true") && ifs.capture == null) {
        cg.pushScope()?;
        let ni: usize = 0;
        while (ni < not_null_vars.len) : (ni += 1) {
            cg.markNarrowedNull(cg.strSlice(not_null_vars.items[ni]))?;
        }
        emitStmt(cg, ifs.cons)?;
        cg.popScope();
        return;
    }
    if (std.mem.eql(u8, test_s, "false") && ifs.capture == null) {
        if (ifs.alt != NO_NODE) {
            cg.pushScope()?;
            let ii: usize = 0;
            while (ii < is_null_vars.len) : (ii += 1) {
                cg.markNarrowedNull(cg.strSlice(is_null_vars.items[ii]))?;
            }
            emitStmt(cg, ifs.alt)?;
            cg.popScope();
        }
        return;
    }

    if (cg.is_state_machine
        && !ifs.is_comptime
        && (stmtNeedsStateMachine(cg, ifs.cons) || (ifs.alt != NO_NODE && stmtNeedsStateMachine(cg, ifs.alt))))
    {
        emitCpsIfStmt(
            cg,
            if_id,
            test_s,
            not_null_vars.items[0..not_null_vars.len],
            is_null_vars.items[0..is_null_vars.len],
        )?;
        * = stmtAlwaysExits(cg, ifs.cons);
        return;
    }

    cg.pushScope()?;
    let cap_needs_drop = false;
    let cap_needs_err = false;
    let has_cap_tmp = false;
    let cap_tmp_buf = OwnedBytes.init(cg.alloc);
    let cap_zig_buf = OwnedBytes.init(cg.alloc);
    let cap_sym_cg = CgStr.empty();
    let cap_aliased_drop = false;
    let prev_drop_alias: CgStr? = null;

    if (cap := ifs.capture) {
        const cap_sym_buf = OwnedBytes.fromSlice(cg.alloc, cg.astIdentText(cap))?;
        const cap_sym = cap_sym_buf.asSlice();
        cap_sym_cg = cg.internStr(cap_sym)?;
        const raw_test_ty = inferCpType(cg, ifs.cond)?;
        const unwrapped_ty = unwrapCaptureType(cg, raw_test_ty)?;
        const flags = captureNeedsRaiiDrop(cg, ifs.cond, cap_sym, ifs.is_ptr_capture, raw_test_ty, unwrapped_ty)?;
        cap_needs_drop = flags.needs_drop;
        cap_needs_err = flags.needs_err_drop;
        const cap_needs_any = cap_needs_drop || cap_needs_err;
        if (!cap_needs_any && !ifs.is_ptr_capture && !std.mem.eql(u8, cap_sym, "_")) {
            if (owner := resolveCaptureDropFlagOwner(cg, ifs.cond)) {
                prev_drop_alias = cg.drop_flag_aliases.get(cap_sym);
                cg.drop_flag_aliases.put(cap_sym, cg.internStr(owner)?)?;
                cap_aliased_drop = true;
            }
        }

        if (std.mem.eql(u8, cap_sym, "_")) {
            cap_zig_buf.appendByte('_')?;
        } else {
            const zn = cg.bindLocalZigName(cap_sym)?;
            cap_zig_buf.appendSlice(zn.asSlice())?;
        }
        cg.var_scope_depth.put(cap_sym, cg.current_scope_depth)?;
        cg.block_locals.put(cap_sym, 1)?;
        if (ifs.is_ptr_capture) {
            cg.mut_borrow_loop_vars.put(cap_sym, 1)?;
        }

        let hdr = OwnedBytes.init(cg.alloc);
        if (cap_needs_any) {
            const tmp_id = cg.nextLambda();
            cap_tmp_buf.appendFmt("__cp_cap_{d}", .{tmp_id})?;
            has_cap_tmp = true;
            hdr.appendFmt("if ({s}) |{s}| {{", .{ test_s, cap_tmp_buf.asSlice() })?;
        } else {
            const ptr_p: []const u8 = if (ifs.is_ptr_capture) "*" else "";
            hdr.appendFmt("if ({s}) |{s}{s}| {{", .{ test_s, ptr_p, cap_zig_buf.asSlice() })?;
        }
        cg.writeToCase(hdr.asSlice())?;

        const zig_ty = if (ifs.is_ptr_capture) blk: {
            const bt_ty = cg.pool.pushType(TypeNode{
                BorrowType: BorrowTypeNode{ is_mut: true, inner: unwrapped_ty, lifetimes: IdRange.empty() },
            })?;
            break :blk mapTypeToOwned(cg, bt_ty)?;
        } else mapTypeToOwned(cg, unwrapped_ty)?;
        cg.setVarType(cap_sym, unwrapped_ty)?;
        cg.setLocalZigType(cap_sym, zig_ty.asSlice())?;
    } else {
        let hdr = OwnedBytes.init(cg.alloc);
        hdr.appendFmt("if ({s}) {{", .{test_s})?;
        cg.writeToCase(hdr.asSlice())?;
    }

    cg.indent();
    if (cap_needs_drop || cap_needs_err) {
        const tmp_opt: ([]const u8)? = if (has_cap_tmp) cap_tmp_buf.asSlice() else null;
        emitCaptureRaiiDeinitFull(
            cg,
            cg.strSlice(cap_sym_cg),
            cap_zig_buf.asSlice(),
            tmp_opt,
            cap_needs_drop,
            cap_needs_err,
        )?;
    } else if (cap := ifs.capture) {
        const cap_sym = cg.astIdentText(cap);
        if (!std.mem.eql(u8, cap_sym, "_")) {
            let ul = OwnedBytes.init(cg.alloc);
            ul.appendFmt("_ = &{s};", .{cap_zig_buf.asSlice()})?;
            cg.writeToCase(ul.asSlice())?;
        }
    }

    let ni: usize = 0;
    while (ni < not_null_vars.len) : (ni += 1) {
        cg.markNarrowedNull(cg.strSlice(not_null_vars.items[ni]))?;
    }
    emitStmtOrBlockBody(cg, ifs.cons)?;
    if (cap := ifs.capture) {
        const cap_sym = cg.astIdentText(cap);
        * = cg.block_locals.remove(cap_sym);
        if (ifs.is_ptr_capture) * = cg.mut_borrow_loop_vars.remove(cap_sym);
        if (cap_needs_drop || cap_needs_err) * = cg.drop_flag_vars.remove(cap_sym);
        if (cap_aliased_drop) {
            if (prev := prev_drop_alias) {
                cg.drop_flag_aliases.put(cap_sym, prev)?;
            } else {
                * = cg.drop_flag_aliases.remove(cap_sym);
            }
        }
    }
    cg.popScope();
    cg.dedent();

    if (ifs.alt != NO_NODE) {
        cg.writeToCase("} else {")?;
        cg.indent();
        cg.pushScope()?;
        let ii: usize = 0;
        while (ii < is_null_vars.len) : (ii += 1) {
            cg.markNarrowedNull(cg.strSlice(is_null_vars.items[ii]))?;
        }
        emitStmtOrBlockBody(cg, ifs.alt)?;
        cg.popScope();
        cg.dedent();
    }
    cg.writeToCase("}")?;
    * = stmtAlwaysExits(cg, ifs.cons);
}

// ============================================================================
// `while` / `inline while` / `while (v := expr)`
// ============================================================================

pub fn emitWhileStmt(cg: *Codegen, w_id: WhileStmtId): RaiiColError!void {
    const ws = cg.pool.getWhileStmt(w_id);
    let not_null_vars = ManagedVec<CgStr>.init(cg.alloc);
    extractNotNullVars(cg, ws.cond, &not_null_vars)?;

    const saved_lval = cg.in_lvalue;
    if (ws.is_ptr_capture) cg.in_lvalue = true;
    const test_code = emitExprToOwned(cg, ws.cond)?;
    cg.in_lvalue = saved_lval;

    let cont_suffix = OwnedBytes.init(cg.alloc);
    if (ws.continue_expr != NO_NODE) {
        const cc = emitExprToOwned(cg, ws.continue_expr)?;
        cont_suffix.appendFmt(" : ({s})", .{cc.asSlice()})?;
    }

    let lbl_prefix = OwnedBytes.init(cg.alloc);
    if (lbl := ws.label) {
        lbl_prefix.appendFmt("{s}: ", .{cg.astIdentText(lbl)})?;
    }
    const inline_prefix: []const u8 = if (ws.is_inline) "inline " else "";

    cg.pushScope()?;
    let cap_needs_drop = false;
    let cap_needs_err = false;
    let has_cap_tmp = false;
    let cap_tmp_buf = OwnedBytes.init(cg.alloc);
    let cap_zig_buf = OwnedBytes.init(cg.alloc);
    let cap_sym_cg = CgStr.empty();
    let cap_aliased_drop = false;
    let prev_drop_alias: CgStr? = null;

    if (cap := ws.capture) {
        const cap_sym_buf = OwnedBytes.fromSlice(cg.alloc, cg.astIdentText(cap))?;
        const cap_sym = cap_sym_buf.asSlice();
        cap_sym_cg = cg.internStr(cap_sym)?;
        const raw_test_ty = inferCpType(cg, ws.cond)?;
        const unwrapped_ty = unwrapCaptureType(cg, raw_test_ty)?;
        const flags = captureNeedsRaiiDrop(cg, ws.cond, cap_sym, ws.is_ptr_capture, raw_test_ty, unwrapped_ty)?;
        cap_needs_drop = flags.needs_drop;
        cap_needs_err = flags.needs_err_drop;
        const cap_needs_any = cap_needs_drop || cap_needs_err;
        if (!cap_needs_any && !ws.is_ptr_capture && !std.mem.eql(u8, cap_sym, "_")) {
            if (owner := resolveCaptureDropFlagOwner(cg, ws.cond)) {
                prev_drop_alias = cg.drop_flag_aliases.get(cap_sym);
                cg.drop_flag_aliases.put(cap_sym, cg.internStr(owner)?)?;
                cap_aliased_drop = true;
            }
        }

        if (std.mem.eql(u8, cap_sym, "_")) {
            cap_zig_buf.appendByte('_')?;
        } else {
            const zn = cg.bindLocalZigName(cap_sym)?;
            cap_zig_buf.appendSlice(zn.asSlice())?;
        }
        cg.var_scope_depth.put(cap_sym, cg.current_scope_depth)?;
        cg.block_locals.put(cap_sym, 1)?;
        if (ws.is_ptr_capture) {
            cg.mut_borrow_loop_vars.put(cap_sym, 1)?;
        }

        let hdr = OwnedBytes.init(cg.alloc);
        if (cap_needs_any && ws.continue_expr == NO_NODE) {
            const tmp_id = cg.nextLambda();
            cap_tmp_buf.appendFmt("__cp_cap_{d}", .{tmp_id})?;
            has_cap_tmp = true;
            hdr.appendFmt(
                "{s}{s}while ({s}) |{s}|{s} {{",
                .{ lbl_prefix.asSlice(), inline_prefix, test_code.asSlice(), cap_tmp_buf.asSlice(), cont_suffix.asSlice() },
            )?;
        } else if (cap_needs_any) {
            hdr.appendFmt(
                "{s}{s}while ({s}) |{s}|{s} {{",
                .{ lbl_prefix.asSlice(), inline_prefix, test_code.asSlice(), cap_zig_buf.asSlice(), cont_suffix.asSlice() },
            )?;
        } else {
            const ptr_p: []const u8 = if (ws.is_ptr_capture) "*" else "";
            hdr.appendFmt(
                "{s}{s}while ({s}) |{s}{s}|{s} {{",
                .{ lbl_prefix.asSlice(), inline_prefix, test_code.asSlice(), ptr_p, cap_zig_buf.asSlice(), cont_suffix.asSlice() },
            )?;
        }
        cg.writeToCase(hdr.asSlice())?;

        const zig_ty = if (ws.is_ptr_capture) blk: {
            const bt_ty = cg.pool.pushType(TypeNode{
                BorrowType: BorrowTypeNode{ is_mut: true, inner: unwrapped_ty, lifetimes: IdRange.empty() },
            })?;
            break :blk mapTypeToOwned(cg, bt_ty)?;
        } else mapTypeToOwned(cg, unwrapped_ty)?;
        cg.setVarType(cap_sym, unwrapped_ty)?;
        cg.setLocalZigType(cap_sym, zig_ty.asSlice())?;
    } else {
        let hdr = OwnedBytes.init(cg.alloc);
        hdr.appendFmt(
            "{s}{s}while ({s}){s} {{",
            .{ lbl_prefix.asSlice(), inline_prefix, test_code.asSlice(), cont_suffix.asSlice() },
        )?;
        cg.writeToCase(hdr.asSlice())?;
    }

    cg.indent();
    if (cap_needs_drop || cap_needs_err) {
        if (!has_cap_tmp && !std.mem.eql(u8, cg.strSlice(cap_sym_cg), "_")) {
            let ul = OwnedBytes.init(cg.alloc);
            ul.appendFmt("_ = &{s};", .{cap_zig_buf.asSlice()})?;
            cg.writeToCase(ul.asSlice())?;
        }
        const tmp_opt: ([]const u8)? = if (has_cap_tmp) cap_tmp_buf.asSlice() else null;
        emitCaptureRaiiDeinitFull(
            cg,
            cg.strSlice(cap_sym_cg),
            cap_zig_buf.asSlice(),
            tmp_opt,
            cap_needs_drop,
            cap_needs_err,
        )?;
    } else if (cap := ws.capture) {
        const cap_sym = cg.astIdentText(cap);
        if (!std.mem.eql(u8, cap_sym, "_")) {
            let ul = OwnedBytes.init(cg.alloc);
            ul.appendFmt("_ = &{s};", .{cap_zig_buf.asSlice()})?;
            cg.writeToCase(ul.asSlice())?;
        }
    }

    let ni: usize = 0;
    while (ni < not_null_vars.len) : (ni += 1) {
        cg.markNarrowedNull(cg.strSlice(not_null_vars.items[ni]))?;
    }
    emitStmtOrBlockBody(cg, ws.body)?;
    if (cap := ws.capture) {
        const cap_sym = cg.astIdentText(cap);
        * = cg.block_locals.remove(cap_sym);
        if (ws.is_ptr_capture) * = cg.mut_borrow_loop_vars.remove(cap_sym);
        if (cap_needs_drop || cap_needs_err) * = cg.drop_flag_vars.remove(cap_sym);
        if (cap_aliased_drop) {
            if (prev := prev_drop_alias) {
                cg.drop_flag_aliases.put(cap_sym, prev)?;
            } else {
                * = cg.drop_flag_aliases.remove(cap_sym);
            }
        }
    }
    cg.popScope();
    cg.dedent();
    cg.writeToCase("}")?;
}

// ============================================================================
// `for` Loops (Raw Header, Comptime Inline, Range, Iterator `.next()`, Slice)
// ============================================================================

fn isPlainIntLiteral(cg: *Codegen, eid: ExprId): bool {
    if (eid == NO_NODE) return false;
    switch (cg.pool.getExpr(eid)) {
        .Lit => |l| switch (l) { .Int => return true, else => return false },
        .Neg => |inner| return isPlainIntLiteral(cg, inner),
        else => return false,
    }
}

fn unwrapRangeIntType(cg: *Codegen, ty_id: TypeId): TypeId {
    let cur = ty_id;
    let depth: usize = 0;
    while (cur != NO_NODE && depth < 10) : (depth += 1) {
        switch (cg.pool.getType(cur)) {
            .USize, .ISize, .U64, .I64, .U32, .I32,
            .U16, .I16, .U8, .I8, .U128, .I128 => return cur,
            .BorrowType => |bt| { cur = bt.inner; },
            .Ref => |id| {
                if (ta_id := cg.type_aliases.get(cg.astIdentText(id))) {
                    cur = cg.pool.getTypeAlias(ta_id).target_ty;
                } else {
                    return NO_NODE;
                }
            },
            else => return NO_NODE,
        }
    }
    return NO_NODE;
}

fn inferRangeLoopType(cg: *Codegen, start_id: ExprId, end_id: ExprId): RaiiColError!TypeId {
    if (!isPlainIntLiteral(cg, end_id)) {
        const end_ty = unwrapRangeIntType(cg, inferCpType(cg, end_id)?);
        if (end_ty != NO_NODE) return end_ty;
    }
    if (!isPlainIntLiteral(cg, start_id)) {
        const start_ty = unwrapRangeIntType(cg, inferCpType(cg, start_id)?);
        if (start_ty != NO_NODE) return start_ty;
    }
    return cg.pool.pushType(TypeNode.I32);
}

pub fn emitForStmt(cg: *Codegen, f_id: ForStmtId): RaiiColError!void {
    const fs = cg.pool.getForStmt(f_id);
    let lbl_prefix = OwnedBytes.init(cg.alloc);
    if (lbl := fs.label) {
        lbl_prefix.appendFmt("{s}: ", .{cg.astIdentText(lbl)})?;
    }

    // 1. Raw Zig `for (a, b) |x, y|` header passthrough
    if (raw_ref := fs.raw_header) {
        const raw = cg.astStrText(raw_ref);
        let pat_str = OwnedBytes.init(cg.alloc);
        if (fs.pat != NO_NODE) {
            switch (cg.pool.getPattern(fs.pat)) {
                .Ident => |id| {
                    if (fs.mode == IterMode.MutBorrow) pat_str.appendByte('*')?;
                    pat_str.appendSlice(cg.astIdentText(id))?;
                },
                .Tuple => |pr| {
                    const pids = cg.pool.getIdSlice(pr);
                    let i: usize = 0;
                    while (i < pids.len) : (i += 1) {
                        if (i > 0) pat_str.appendSlice(", ")?;
                        switch (cg.pool.getPattern(pids[i])) {
                            .Ident => |id| {
                                if (i == 0 && fs.mode == IterMode.MutBorrow) pat_str.appendByte('*')?;
                                pat_str.appendSlice(cg.astIdentText(id))?;
                            },
                            else => pat_str.appendSlice("item")?,
                        }
                    }
                },
                else => pat_str.appendSlice("item")?,
            }
        } else {
            pat_str.appendSlice("item")?;
        }
        const inline_p: []const u8 = if (fs.is_comptime) "inline " else "";
        let hdr = OwnedBytes.init(cg.alloc);
        hdr.appendFmt("{s}{s}for ({s}) |{s}| {{", .{ lbl_prefix.asSlice(), inline_p, raw, pat_str.asSlice() })?;
        cg.writeToCase(hdr.asSlice())?;
        cg.indent();
        emitStmtOrBlockBody(cg, fs.body)?;
        cg.dedent();
        cg.writeToCase("}")?;
        return;
    }

    // 2. `comptime for` -> `inline for`
    if (fs.is_comptime) {
        let bound_id_buf = OwnedBytes.fromSlice(cg.alloc, "item")?;
        if (fs.pat != NO_NODE) {
            switch (cg.pool.getPattern(fs.pat)) {
                .Ident => |id| {
                    bound_id_buf.clear();
                    bound_id_buf.appendSlice(cg.astIdentText(id))?;
                },
                .Wildcard => {
                    bound_id_buf.clear();
                    bound_id_buf.appendByte('_')?;
                },
                else => {},
            }
        }
        const bound_id = bound_id_buf.asSlice();
        let hdr = OwnedBytes.init(cg.alloc);
        if (fs.expr != NO_NODE) {
            switch (cg.pool.getExpr(fs.expr)) {
                .Range => |r| {
                    const sc = emitExprToOwned(cg, r.start)?;
                    const ec = emitExprToOwned(cg, r.end)?;
                    if (r.inclusive) {
                        hdr.appendFmt("{s}inline for ({s}..({s} + 1)) |{s}| {{", .{ lbl_prefix.asSlice(), sc.asSlice(), ec.asSlice(), bound_id })?;
                    } else {
                        hdr.appendFmt("{s}inline for ({s}..{s}) |{s}| {{", .{ lbl_prefix.asSlice(), sc.asSlice(), ec.asSlice(), bound_id })?;
                    }
                },
                else => {
                    const cc = emitExprToOwned(cg, fs.expr)?;
                    hdr.appendFmt("{s}inline for ({s}) |{s}| {{", .{ lbl_prefix.asSlice(), cc.asSlice(), bound_id })?;
                },
            }
        }
        cg.writeToCase(hdr.asSlice())?;
        cg.indent();
        emitStmtOrBlockBody(cg, fs.body)?;
        cg.dedent();
        cg.writeToCase("}")?;
        return;
    }

    const tmp_id = cg.nextTmp();

    // 3. Numeric range `for (i of start..end)` / `start..=end`
    if (fs.expr != NO_NODE) {
        switch (cg.pool.getExpr(fs.expr)) {
            .Range => |r| {
                const start_code = emitExprToOwned(cg, r.start)?;
                const end_code = emitExprToOwned(cg, r.end)?;
                const op: []const u8 = if (r.inclusive) "<=" else "<";
                const loop_cp_ty = inferRangeLoopType(cg, r.start, r.end)?;
                const loop_zig_ty = mapTypeToOwned(cg, loop_cp_ty)?;

                cg.pushScope()?;
                let zig_id = OwnedBytes.init(cg.alloc);
                let bound_sym_id: Ident? = null;
                if (fs.pat != NO_NODE) {
                    switch (cg.pool.getPattern(fs.pat)) {
                        .Ident => |id| {
                            const sym = cg.astIdentText(id);
                            if (std.mem.eql(u8, sym, "_")) {
                                zig_id.appendFmt("__cp_unused_idx_{d}", .{tmp_id})?;
                            } else {
                                const zn = cg.bindLocalZigName(sym)?;
                                zig_id.appendSlice(zn.asSlice())?;
                                bound_sym_id = id;
                                cg.setVarType(sym, loop_cp_ty)?;
                                cg.setLocalZigType(sym, loop_zig_ty.asSlice())?;
                                cg.block_locals.put(sym, 1)?;
                            }
                        },
                        .Wildcard => {
                            zig_id.appendFmt("__cp_unused_idx_{d}", .{tmp_id})?;
                        },
                        else => {
                            cg.reportErrorAt(fs.span, "Range loop only supports identifier pattern")?;
                            zig_id.appendFmt("__cp_unused_idx_{d}", .{tmp_id})?;
                        },
                    }
                } else {
                    zig_id.appendFmt("__cp_unused_idx_{d}", .{tmp_id})?;
                }

                cg.writeToCase("{")?;
                cg.indent();
                let l1 = OwnedBytes.init(cg.alloc);
                l1.appendFmt("var {s}: {s} = {s};", .{ zig_id.asSlice(), loop_zig_ty.asSlice(), start_code.asSlice() })?;
                cg.writeToCase(l1.asSlice())?;
                let l2 = OwnedBytes.init(cg.alloc);
                l2.appendFmt("_ = &{s};", .{zig_id.asSlice()})?;
                cg.writeToCase(l2.asSlice())?;
                let l3 = OwnedBytes.init(cg.alloc);
                l3.appendFmt("const __end_{d} = {s};", .{ tmp_id, end_code.asSlice() })?;
                cg.writeToCase(l3.asSlice())?;
                let l4 = OwnedBytes.init(cg.alloc);
                l4.appendFmt(
                    "{s}while ({s} {s} __end_{d}) : ({s} += 1) {{",
                    .{ lbl_prefix.asSlice(), zig_id.asSlice(), op, tmp_id, zig_id.asSlice() },
                )?;
                cg.writeToCase(l4.asSlice())?;
                cg.indent();
                emitStmtOrBlockBody(cg, fs.body)?;
                cg.dedent();
                cg.writeToCase("}")?;
                cg.dedent();
                cg.writeToCase("}")?;
                if (bid := bound_sym_id) * = cg.block_locals.remove(cg.astIdentText(bid));
                cg.popScope();
                return;
            },
            else => {},
        }
    }

    // 4. Collection / Iterator Stream `for` with Borrow / MutBorrow / Move enforcement
    switch (fs.mode) {
        .MutBorrow => checkMutationAllowed(cg, fs.expr, "mutable 'for *' iteration")?,
        .Borrow => checkReadAllowed(cg, fs.expr)?,
        .Move => {
            if (fs.expr != NO_NODE) {
                switch (cg.pool.getExpr(fs.expr)) {
                    .Ident => |cid| checkActiveBorrowsBeforeMove(cg, cg.astIdentText(cid))?,
                    else => {},
                }
            }
        },
    }

    const expr_code = emitExprToOwned(cg, fs.expr)?;
    let locked_coll = CgStr.empty();
    if (fs.mode != IterMode.Move && fs.expr != NO_NODE) {
        switch (cg.pool.getExpr(fs.expr)) {
            .Ident => |cid| {
                const cname = cg.astIdentText(cid);
                cg.loop_borrowed_containers.put(cname, 1)?;
                locked_coll = cg.internStr(cname)?;
            },
            else => {},
        }
    }

    // 4a. Check iterator `.next()` stream path
    const expr_ty = inferCpType(cg, fs.expr)?;
    let clean_tname: ([]const u8)? = null;
    if (expr_ty != NO_NODE) {
        switch (cg.pool.getType(expr_ty)) {
            .Ref => |id| { clean_tname = cg.astIdentText(id); },
            .BorrowType => |bt| {
                if (bt.inner != NO_NODE) {
                    switch (cg.pool.getType(bt.inner)) {
                        .Ref => |id| { clean_tname = cg.astIdentText(id); },
                        else => {},
                    }
                }
            },
            else => {},
        }
    }
    let has_next = false;
    let next_ret_ty: TypeId = NO_NODE;
    if (tn := clean_tname) {
        if (std.mem.eql(u8, tn, "VecDeque")
            || std.mem.eql(u8, tn, "BinaryHeap")
            || std.mem.eql(u8, tn, "BTreeMap")
            || std.mem.eql(u8, tn, "BTreeSet"))
        {
            has_next = true;
        }
        if (lm := lookupMethod(cg, tn, "next")?) {
            has_next = true;
            next_ret_ty = lm.ret_ty;
        }
    }

    if (has_next) {
        let iter_var = OwnedBytes.init(cg.alloc);
        const is_ident = fs.expr != NO_NODE && switch (cg.pool.getExpr(fs.expr)) {
            .Ident => true,
            else => false,
        };
        if (is_ident) {
            iter_var.appendSlice(expr_code.asSlice())?;
        } else {
            iter_var.appendFmt("__iter_{d}", .{tmp_id})?;
            let iv_line = OwnedBytes.init(cg.alloc);
            iv_line.appendFmt("var {s} = {s};", .{ iter_var.asSlice(), expr_code.asSlice() })?;
            cg.writeToCase(iv_line.asSlice())?;
        }
        const item_ty = unwrapCaptureType(cg, next_ret_ty)?;
        cg.pushScope()?;
        let bound_id: Ident? = null;
        if (fs.pat != NO_NODE) {
            switch (cg.pool.getPattern(fs.pat)) {
                .Ident => |id| {
                    const sym = cg.astIdentText(id);
                    if (std.mem.eql(u8, sym, "_")) {
                        let hdr = OwnedBytes.init(cg.alloc);
                        hdr.appendFmt("{s}while ({s}.next()) |_| {{", .{ lbl_prefix.asSlice(), iter_var.asSlice() })?;
                        cg.writeToCase(hdr.asSlice())?;
                        cg.indent();
                    } else {
                        const zn = cg.bindLocalZigName(sym)?;
                        cg.setVarType(sym, item_ty)?;
                        cg.setLocalZigType(sym, "anytype")?;
                        cg.block_locals.put(sym, 1)?;
                        bound_id = id;
                        let hdr = OwnedBytes.init(cg.alloc);
                        hdr.appendFmt("{s}while ({s}.next()) |{s}| {{", .{ lbl_prefix.asSlice(), iter_var.asSlice(), zn.asSlice() })?;
                        cg.writeToCase(hdr.asSlice())?;
                        cg.indent();
                        let ul = OwnedBytes.init(cg.alloc);
                        ul.appendFmt("_ = &{s};", .{zn.asSlice()})?;
                        cg.writeToCase(ul.asSlice())?;
                    }
                },
                else => {
                    let hdr = OwnedBytes.init(cg.alloc);
                    hdr.appendFmt("{s}while ({s}.next()) |_| {{", .{ lbl_prefix.asSlice(), iter_var.asSlice() })?;
                    cg.writeToCase(hdr.asSlice())?;
                    cg.indent();
                },
            }
        }
        emitStmtOrBlockBody(cg, fs.body)?;
        cg.dedent();
        cg.writeToCase("}")?;
        if (bid := bound_id) * = cg.block_locals.remove(cg.astIdentText(bid));
        if (!locked_coll.isEmpty()) * = cg.loop_borrowed_containers.remove(cg.strSlice(locked_coll));
        cg.popScope();
        return;
    }

    // 4b. Slice / Array iteration path
    const ec_s = expr_code.asSlice();
    const is_native_slice = std.mem.endsWith(u8, ec_s, ".items") || std.mem.endsWith(u8, ec_s, ".values()");
    let for_target = OwnedBytes.init(cg.alloc);
    let ptr_star: []const u8 = "";
    switch (fs.mode) {
        .MutBorrow => {
            ptr_star = "*";
            if (is_native_slice) {
                for_target.appendSlice(ec_s)?;
            } else {
                for_target.appendFmt("cp_mut_slice(&{s})", .{ec_s})?;
            }
        },
        .Borrow => {
            if (is_native_slice) {
                for_target.appendSlice(ec_s)?;
            } else {
                for_target.appendFmt("cp_iter_slice({s})", .{ec_s})?;
            }
        },
        .Move => {
            if (fs.expr != NO_NODE) {
                switch (cg.pool.getExpr(fs.expr)) {
                    .Ident => |cid| {
                        const cname = cg.astIdentText(cid);
                        cg.markMoved(cname)?;
                        emitMoveDropFlag(cg, cname)?;
                    },
                    else => {},
                }
            }
            if (is_native_slice) {
                for_target.appendSlice(ec_s)?;
            } else {
                for_target.appendFmt("cp_iter_slice({s})", .{ec_s})?;
            }
        },
    }

    cg.pushScope()?;
    let loop_ident_id: Ident? = null;
    if (fs.pat != NO_NODE) {
        switch (cg.pool.getPattern(fs.pat)) {
            .Wildcard => {
                let hdr = OwnedBytes.init(cg.alloc);
                hdr.appendFmt("{s}for ({s}) |_| {{", .{ lbl_prefix.asSlice(), for_target.asSlice() })?;
                cg.writeToCase(hdr.asSlice())?;
                cg.indent();
            },
            .Ident => |id| {
                const sym = cg.astIdentText(id);
                if (std.mem.eql(u8, sym, "_")) {
                    let hdr = OwnedBytes.init(cg.alloc);
                    hdr.appendFmt("{s}for ({s}) |_| {{", .{ lbl_prefix.asSlice(), for_target.asSlice() })?;
                    cg.writeToCase(hdr.asSlice())?;
                    cg.indent();
                } else {
                    const zn = cg.bindLocalZigName(sym)?;
                    cg.setLocalZigType(sym, "anytype")?;
                    cg.block_locals.put(sym, 1)?;
                    loop_ident_id = id;
                    if (fs.mode == IterMode.MutBorrow) cg.mut_borrow_loop_vars.put(sym, 1)?;
                    if (expr_ty != NO_NODE) {
                        let base_ty = expr_ty;
                        switch (cg.pool.getType(base_ty)) {
                            .BorrowType => |bt| { base_ty = bt.inner; },
                            else => {},
                        }
                        if (base_ty != NO_NODE) {
                            switch (cg.pool.getType(base_ty)) {
                                .Array => |inner| cg.setVarType(sym, inner)?,
                                else => {},
                            }
                        }
                    }
                    let hdr = OwnedBytes.init(cg.alloc);
                    hdr.appendFmt("{s}for ({s}) |{s}{s}| {{", .{ lbl_prefix.asSlice(), for_target.asSlice(), ptr_star, zn.asSlice() })?;
                    cg.writeToCase(hdr.asSlice())?;
                    cg.indent();
                    let ul = OwnedBytes.init(cg.alloc);
                    ul.appendFmt("_ = &{s};", .{zn.asSlice()})?;
                    cg.writeToCase(ul.asSlice())?;
                    if (fs.mode == IterMode.Move) {
                        cg.drop_flag_vars.put(sym, 1)?;
                        let fl = OwnedBytes.init(cg.alloc);
                        fl.appendFmt("var __{s}_moved = false; _ = &__{s}_moved;", .{ sym, sym })?;
                        cg.writeToCase(fl.asSlice())?;
                        const drop_body = buildDropCallSnippet(cg.alloc, zn.asSlice())?;
                        let dl = OwnedBytes.init(cg.alloc);
                        dl.appendFmt("defer if (!__{s}_moved) {{ __{s}_moved = true; {s} }};", .{ sym, sym, drop_body.asSlice() })?;
                        cg.writeToCase(dl.asSlice())?;
                    }
                }
            },
            .Tuple => |elems_r| {
                let item_var = OwnedBytes.init(cg.alloc);
                item_var.appendFmt("__item_{d}", .{tmp_id})?;
                let hdr = OwnedBytes.init(cg.alloc);
                hdr.appendFmt("{s}for ({s}) |{s}{s}| {{", .{ lbl_prefix.asSlice(), for_target.asSlice(), ptr_star, item_var.asSlice() })?;
                cg.writeToCase(hdr.asSlice())?;
                cg.indent();
                const pids = cg.pool.getIdSlice(elems_r);
                let pi: usize = 0;
                while (pi < pids.len) : (pi += 1) {
                    switch (cg.pool.getPattern(pids[pi])) {
                        .Ident => |id| {
                            const sym = cg.astIdentText(id);
                            if (std.mem.eql(u8, sym, "_")) continue;
                            const zn = cg.bindLocalZigName(sym)?;
                            cg.setLocalZigType(sym, "anytype")?;
                            let bl = OwnedBytes.init(cg.alloc);
                            bl.appendFmt("const {s} = cp_unpack_elem({s}, {d}); _ = &{s};", .{ zn.asSlice(), item_var.asSlice(), pi, zn.asSlice() })?;
                            cg.writeToCase(bl.asSlice())?;
                        },
                        else => {},
                    }
                }
            },
            .Object => |props_r| {
                let item_var = OwnedBytes.init(cg.alloc);
                item_var.appendFmt("__item_{d}", .{tmp_id})?;
                let hdr = OwnedBytes.init(cg.alloc);
                hdr.appendFmt("{s}for ({s}) |{s}{s}| {{", .{ lbl_prefix.asSlice(), for_target.asSlice(), ptr_star, item_var.asSlice() })?;
                cg.writeToCase(hdr.asSlice())?;
                cg.indent();
                const pids = cg.pool.getIdSlice(props_r);
                let pi: usize = 0;
                while (pi < pids.len) : (pi += 1) {
                    const prop = cg.pool.getObjectPatProp(pids[pi]);
                    if (prop.is_rest) continue;
                    const key_s = cg.astIdentText(prop.key);
                    let bname = key_s;
                    if (prop.val != NO_NODE) {
                        switch (cg.pool.getPattern(prop.val)) {
                            .Ident => |id| { bname = cg.astIdentText(id); },
                            .Wildcard => continue,
                            else => {},
                        }
                    }
                    const zn = cg.bindLocalZigName(bname)?;
                    cg.setLocalZigType(bname, "anytype")?;
                    let bl = OwnedBytes.init(cg.alloc);
                    bl.appendFmt("const {s} = {s}.{s}; _ = &{s};", .{ zn.asSlice(), item_var.asSlice(), key_s, zn.asSlice() })?;
                    cg.writeToCase(bl.asSlice())?;
                }
            },
            else => {
                let hdr = OwnedBytes.init(cg.alloc);
                hdr.appendFmt("{s}for ({s}) |_| {{", .{ lbl_prefix.asSlice(), for_target.asSlice() })?;
                cg.writeToCase(hdr.asSlice())?;
                cg.indent();
            },
        }
    }

    emitStmtOrBlockBody(cg, fs.body)?;
    if (lid := loop_ident_id) {
        const li = cg.astIdentText(lid);
        * = cg.block_locals.remove(li);
        if (fs.mode == IterMode.MutBorrow) * = cg.mut_borrow_loop_vars.remove(li);
        if (fs.mode == IterMode.Move) * = cg.drop_flag_vars.remove(li);
    }
    if (!locked_coll.isEmpty()) * = cg.loop_borrowed_containers.remove(cg.strSlice(locked_coll));
    cg.popScope();
    cg.dedent();
    cg.writeToCase("}")?;
}

// ============================================================================
// `try { ... } catch (e) { ... }` & Local Trampoline `fn`
// ============================================================================

pub fn emitTryCatchStmt(cg: *Codegen, tc_id: TryCatchStmtId): RaiiColError!void {
    const tc = cg.pool.getTryCatch(tc_id);
    if (tc.catch_body == NO_NODE) {
        const old_in_try = cg.in_try_region;
        cg.in_try_region = true;
        cg.pushScope()?;
        const sids = cg.pool.getIdSlice(tc.try_block.body);
        let i: usize = 0;
        while (i < sids.len) : (i += 1) {
            emitStmt(cg, sids[i])?;
        }
        cg.popScope();
        cg.in_try_region = old_in_try;
        return;
    }

    const try_err_ty = ErrorType.DefaultError;
    let err_zig_buf = OwnedBytes.init(cg.alloc);
    mapErrorType(cg, try_err_ty, &err_zig_buf)?;
    const id = cg.nextTmp();

    let blk_label = OwnedBytes.init(cg.alloc);
    blk_label.appendFmt("__try_blk_{d}", .{id})?;
    let err_var = OwnedBytes.init(cg.alloc);
    err_var.appendFmt("__try_err_{d}", .{id})?;
    let flag_var = OwnedBytes.init(cg.alloc);
    flag_var.appendFmt("__try_failed_{d}", .{id})?;

    let l1 = OwnedBytes.init(cg.alloc);
    l1.appendFmt("var {s}: {s} = undefined; _ = &{s};", .{ err_var.asSlice(), err_zig_buf.asSlice(), err_var.asSlice() })?;
    cg.writeToCase(l1.asSlice())?;
    let l2 = OwnedBytes.init(cg.alloc);
    l2.appendFmt("var {s}: bool = false; _ = &{s};", .{ flag_var.asSlice(), flag_var.asSlice() })?;
    cg.writeToCase(l2.asSlice())?;
    let l3 = OwnedBytes.init(cg.alloc);
    l3.appendFmt("{s}: {{", .{blk_label.asSlice()})?;
    cg.writeToCase(l3.asSlice())?;
    cg.indent();

    const old_in_try = cg.in_try_region;
    const old_has = cg.has_try_catch_target;
    const old_target = cg.try_catch_target;
    cg.in_try_region = true;
    cg.has_try_catch_target = true;
    cg.try_catch_target = CgTryTarget{
        err_var: cg.internStr(err_var.asSlice())?,
        ok_var: cg.internStr(flag_var.asSlice())?,
        blk_label: cg.internStr(blk_label.asSlice())?,
        err_ty: try_err_ty,
    };

    cg.pushScope()?;
    let i: usize = 0;
    while (i < tc.try_block.body.len) : (i += 1) {
        const st_id = cg.pool.getIdSlice(tc.try_block.body)[i];
        emitStmt(cg, st_id)?;
    }
    cg.popScope();
    cg.in_try_region = old_in_try;
    cg.has_try_catch_target = old_has;
    cg.try_catch_target = old_target;
    cg.dedent();
    cg.writeToCase("}")?;

    let c_hdr = OwnedBytes.init(cg.alloc);
    c_hdr.appendFmt("if ({s}) {{", .{flag_var.asSlice()})?;
    cg.writeToCase(c_hdr.asSlice())?;
    cg.indent();
    cg.pushScope()?;
    if (eid := tc.err_ident) {
        const ename = cg.astIdentText(eid);
        const zig_eid = cg.bindLocalZigName(ename)?;
        let bl = OwnedBytes.init(cg.alloc);
        bl.appendFmt("const {s} = {s}; _ = &{s};", .{ zig_eid.asSlice(), err_var.asSlice(), zig_eid.asSlice() })?;
        cg.writeToCase(bl.asSlice())?;
        const cp_err_ty = errorTypeToCpType(cg, try_err_ty)?;
        const ename_now = cg.astIdentText(eid);
        cg.setVarType(ename_now, cp_err_ty)?;
        if (!cg.is_state_machine) cg.setLocalZigType(ename_now, "anyerror")?;
    }
    emitStmtOrBlockBody(cg, tc.catch_body)?;
    cg.popScope();
    cg.dedent();
    cg.writeToCase("}")?;
}

pub fn emitLocalFuncStmt(cg: *Codegen, fn_id: FuncId): RaiiColError!void {
    const f = cg.pool.getFunc(fn_id);
    const fname_buf = OwnedBytes.fromSlice(cg.alloc, cg.astIdentText(f.ident))?;
    const fname = fname_buf.asSlice();
    cg.local_trampolines.put(fname, 1)?;
    let struct_name = OwnedBytes.init(cg.alloc);
    struct_name.appendFmt("__cp_trampoline_{s}", .{fname})?;
    let s_hdr = OwnedBytes.init(cg.alloc);
    s_hdr.appendFmt("const {s} = struct {{", .{struct_name.asSlice()})?;
    cg.writeToCase(s_hdr.asSlice())?;
    cg.indent();

    cg.pushScope()?;
    let saved_shadow_keys = ManagedVec<CgStr>.init(cg.alloc);
    let saved_shadow_had = ManagedVec<u8>.init(cg.alloc);
    let saved_shadow_vals = ManagedVec<CgStr>.init(cg.alloc);
    let params_str = OwnedBytes.init(cg.alloc);
    const pids = cg.pool.getIdSlice(f.params);
    let pi: usize = 0;
    while (pi < pids.len) : (pi += 1) {
        const p = cg.pool.getParam(pids[pi]);
        const pname_buf = OwnedBytes.fromSlice(cg.alloc, cg.astIdentText(p.ident))?;
        const pname = pname_buf.asSlice();
        let mapped_ty = OwnedBytes.init(cg.alloc);
        if (p.ty != NO_NODE) {
            switch (cg.pool.getType(p.ty)) {
                .Ref => |id| {
                    if (cg.trait_defs.contains(cg.astIdentText(id))) {
                        mapped_ty.appendSlice("anytype")?;
                    } else {
                        mapTypeToZig(cg, p.ty, &mapped_ty)?;
                    }
                },
                .CStr => mapped_ty.appendSlice(if (p.is_mut) "[*:0]u8" else "[*:0]const u8")?,
                else => mapTypeToZig(cg, p.ty, &mapped_ty)?,
            }
        } else {
            mapped_ty.appendSlice("anytype")?;
        }
        const shadows_outer = cg.current_fn_params.contains(pname)
            || cg.locals.contains(pname)
            || cg.globals.contains(pname)
            || cg.fn_sigs.contains(pname)
            || cg.class_defs.contains(pname)
            || cg.enum_defs.contains(pname)
            || cg.trait_defs.contains(pname)
            || std.mem.eql(u8, pname, "std")
            || std.mem.eql(u8, pname, "test")
            || std.mem.eql(u8, pname, "expect_eq")
            || std.mem.eql(u8, pname, "main")
            || std.mem.eql(u8, pname, "joinAll");
        let emit_name = OwnedBytes.init(cg.alloc);
        if (shadows_outer) {
            saved_shadow_keys.push(cg.internStr(pname)?)?;
            if (old_rn := cg.param_shadow_renames.get(pname)) {
                saved_shadow_had.push(1)?;
                saved_shadow_vals.push(old_rn)?;
            } else {
                saved_shadow_had.push(0)?;
                saved_shadow_vals.push(CgStr{ start: 0, len: 0 })?;
            }
            emit_name.appendFmt("_ip_{s}", .{pname})?;
            cg.param_shadow_renames.put(pname, cg.internStr(emit_name.asSlice())?)?;
        } else {
            const zn = cg.bindLocalZigName(pname)?;
            emit_name.appendSlice(zn.asSlice())?;
        }
        cg.setLocalZigType(pname, mapped_ty.asSlice())?;
        if (pi > 0) params_str.appendSlice(", ")?;
        if (p.is_comptime) params_str.appendSlice("comptime ")?;
        if (p.is_noalias) params_str.appendSlice("noalias ")?;
        params_str.appendFmt("{s}: {s}", .{ emit_name.asSlice(), mapped_ty.asSlice() })?;
    }

    let is_inline = false;
    let is_c = false;
    let has_callconv = false;
    let cc_buf = OwnedBytes.init(cg.alloc);
    const metas = cg.pool.getIdSlice(f.meta);
    let mi: usize = 0;
    while (mi < metas.len) : (mi += 1) {
        const m = cg.pool.getMetaItem(metas[mi]);
        const mn = cg.astIdentText(m.name);
        if (std.mem.eql(u8, mn, "inline")) is_inline = true;
        if (std.mem.eql(u8, mn, "c") || std.mem.eql(u8, mn, "extern")) is_c = true;
        if (std.mem.eql(u8, mn, "callconv")) {
            has_callconv = true;
            formatCallconvMeta(cg, m, &cc_buf)?;
        }
    }
    if (!has_callconv && is_c) {
        cc_buf.appendSlice("callconv(.c) ")?;
    }
    const inline_kw: []const u8 = if (is_inline) "inline " else "";
    const zig_ret = if (f.return_type != NO_NODE)
        mapTypeToOwned(cg, f.return_type)?
    else
        OwnedBytes.fromSlice(cg.alloc, "void")?;

    let fn_hdr = OwnedBytes.init(cg.alloc);
    fn_hdr.appendFmt(
        "pub {s}fn {s}({s}) {s}{s} {{",
        .{ inline_kw, fname, params_str.asSlice(), cc_buf.asSlice(), zig_ret.asSlice() },
    )?;
    cg.writeToCase(fn_hdr.asSlice())?;
    cg.indent();

    let ref_map = ManagedStringMap<bool>.init(cg.alloc);
    findReferencedVarsInBlock(cg.pool, cg.source, f.body, &ref_map)?;
    pi = 0;
    while (pi < pids.len) : (pi += 1) {
        const p = cg.pool.getParam(pids[pi]);
        const pname = cg.astIdentText(p.ident);
        if (!p.is_comptime && !ref_map.contains(pname)) {
            const zp = if (rn := cg.param_shadow_renames.get(pname))
                OwnedBytes.fromSlice(cg.alloc, cg.strSlice(rn))?
            else
                cg.resolveLocalZigName(pname)?;
            let ul = OwnedBytes.init(cg.alloc);
            ul.appendFmt("_ = {s};", .{zp.asSlice()})?;
            cg.writeToCase(ul.asSlice())?;
        }
    }

    const saved_sm = cg.is_state_machine;
    const saved_async = cg.current_fn_is_async;
    cg.is_state_machine = false;
    cg.current_fn_is_async = false;
    let si: usize = 0;
    while (si < f.body.body.len) : (si += 1) {
        const st_id = cg.pool.getIdSlice(f.body.body)[si];
        emitStmt(cg, st_id)?;
    }
    cg.is_state_machine = saved_sm;
    cg.current_fn_is_async = saved_async;
    let ri: usize = 0;
    while (ri < saved_shadow_keys.len) : (ri += 1) {
        const k = cg.strSlice(saved_shadow_keys.items[ri]);
        if (saved_shadow_had.items[ri] != 0) {
            cg.param_shadow_renames.put(k, saved_shadow_vals.items[ri])?;
        } else {
            * = cg.param_shadow_renames.remove(k);
        }
    }
    cg.popScope();

    cg.dedent();
    cg.writeToCase("}")?;
    cg.dedent();
    let end_line = OwnedBytes.init(cg.alloc);
    end_line.appendFmt("}};\n_ = @TypeOf({s});", .{struct_name.asSlice()})?;
    cg.writeToCase(end_line.asSlice())?;
}
