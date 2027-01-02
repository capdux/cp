// cpc_cp/src/codegen/expr/control.cp
// 1:1 lossless port of `cpc/src/codegen/expr/control.rs`.
// Emits optional chaining (`?.`, `?.()`), `match` dispatch, `if` expressions
// (including `if (v := opt)` / `|*v|` captures & comptime), `new`, `await`
// (`join` JoinBarrier + async calls + single `CpTask`), member access,
// arrow closures (sync block lambdas & async state machines), `unsafe`,
// `comptime`, and `arena` blocks.

import std from "std";
import {
    OwnedBytes, ManagedVec, ManagedStringMap, RaiiColError,
} from "cap:col";
import { Span, NO_NODE } from "../../span.cp";
import {
    IdRange, TypeId, ExprId, StmtId, BlockStmt, Lit, BinaryOp, ArrowBody,
} from "../../ast.cp";
import {
    findReferencedVarsInExpr, findReferencedVarsInBlock, getDeclaredVarsInBlock,
} from "../../ast_visitor.cp";
import { appendEscapedZigIdent } from "../zig_escape.cp";
import { ReceiverMode } from "../prelude.cp";
import { Codegen, CgStr } from "../state.cp";
import {
    splitBeforeGenericOrCall, resolveTypeAliasSym, isNumericType,
    extractNotNullVars, extractIsNullVars, mapTypeName, mapTypeToOwned,
    lookupMethod,
} from "../types_map.cp";
import { inferCpType } from "../types_infer.cp";
import { inferZigType, inferZigExprType } from "../types_infer_zig.cp";
import { emitStmt } from "../stmt.cp";
import { emitMatchExpr } from "../pattern.cp";
import { emitCurrentCase, advanceState } from "./builtin.cp";
import {
    emitExprToOwned, emitLvalueExpr, wrapReceiverIfNeeded,
} from "./mod.cp";

fn isAsciiAlpha(b: u8): bool {
    return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z');
}

fn isAsciiUpper(b: u8): bool {
    return b >= 'A' && b <= 'Z';
}

fn isAsciiAlnum(b: u8): bool {
    return isAsciiAlpha(b) || (b >= '0' && b <= '9');
}

pub fn isUntypedNumericLit(cg: *Codegen, expr_id: ExprId): bool? {
    if (expr_id == NO_NODE) return null;
    switch (cg.pool.getExpr(expr_id)) {
        .Lit => |l| return switch (l) {
            .Float => true,
            .Int => false,
            else => null,
        },
        .Neg => |inner| return isUntypedNumericLit(cg, inner),
        .If => |if_id| {
            const i = cg.pool.getIfExpr(if_id);
            if (i.alt == NO_NODE || i.is_comptime) return null;
            const c = isUntypedNumericLit(cg, i.cons) orelse return null;
            const a = isUntypedNumericLit(cg, i.alt) orelse return null;
            return c || a;
        },
        else => return null,
    }
}

pub fn numericTargetZigTypeForIfLit(
    cg: *Codegen,
    ty_id: TypeId,
    if_expr_id: ExprId,
): RaiiColError!(OwnedBytes?) {
    if (if_expr_id == NO_NODE || ty_id == NO_NODE) return null;
    switch (cg.pool.getExpr(if_expr_id)) {
        .If => |if_id| {
            const i = cg.pool.getIfExpr(if_id);
            if (i.alt == NO_NODE || i.is_comptime) return null;
        },
        else => return null,
    }
    if (!isNumericType(cg, ty_id)) return null;
    const is_float_lit = isUntypedNumericLit(cg, if_expr_id) orelse return null;
    if (is_float_lit) {
        const is_f = switch (cg.pool.getType(ty_id)) { .F32, .F64 => true, else => false };
        if (!is_f) return null;
    }
    return mapTypeToOwned(cg, ty_id)?;
}

pub fn tryEmitRuntimeIfWithNumericType(
    cg: *Codegen,
    expr_id: ExprId,
    target_zig_ty: []const u8,
    out: *OwnedBytes,
): RaiiColError!bool {
    if (expr_id == NO_NODE) return false;
    const if_id = switch (cg.pool.getExpr(expr_id)) {
        .If => |id| id,
        else => return false,
    };
    const if_e = cg.pool.getIfExpr(if_id);
    if (if_e.is_comptime || if_e.alt == NO_NODE) return false;
    if (isUntypedNumericLit(cg, if_e.cons) == null || isUntypedNumericLit(cg, if_e.alt) == null) {
        return false;
    }

    let nn_vars = ManagedVec<CgStr>.init(cg.alloc);
    let in_vars = ManagedVec<CgStr>.init(cg.alloc);
    extractNotNullVars(cg, if_e.cond, &nn_vars)?;
    extractIsNullVars(cg, if_e.cond, &in_vars)?;

    let test_s = if (if_e.is_ptr_capture) emitLvalueExpr(cg, if_e.cond)? else emitExprToOwned(cg, if_e.cond)?;

    cg.pushScope()?;
    let ni: usize = 0;
    while (ni < nn_vars.len) : (ni += 1) {
        cg.markNarrowedNull(cg.strSlice(nn_vars.items[ni]))?;
    }
    let cap_zig = OwnedBytes.init(cg.alloc);
    let has_cap = false;
    let cap_sym_tracked: []const u8 = "";
    if (cap := if_e.capture) {
        has_cap = true;
        const csym = cg.astIdentText(cap);
        cg.setLocalZigType(csym, "anytype")?;
        cg.block_locals.put(csym, 1)?;
        cap_sym_tracked = csym;
        if (std.mem.eql(u8, csym, "_")) {
            cap_zig.appendByte('_')?;
        } else {
            let bn = cg.bindLocalZigName(csym)?;
            cap_zig.appendSlice(bn.asSlice())?;
        }
    }
    let cons_s = OwnedBytes.init(cg.alloc);
    if (!tryEmitRuntimeIfWithNumericType(cg, if_e.cons, target_zig_ty, &cons_s)?) {
        let raw_c = emitExprToOwned(cg, if_e.cons)?;
        cons_s.appendFmt("@as({s}, {s})", .{ target_zig_ty, raw_c.asSlice() })?;
    }
    if (cap_sym_tracked.len > 0) {
        * = cg.block_locals.remove(cap_sym_tracked);
    }
    cg.popScope();

    cg.pushScope()?;
    let ii: usize = 0;
    while (ii < in_vars.len) : (ii += 1) {
        cg.markNarrowedNull(cg.strSlice(in_vars.items[ii]))?;
    }
    let alt_s = OwnedBytes.init(cg.alloc);
    if (!tryEmitRuntimeIfWithNumericType(cg, if_e.alt, target_zig_ty, &alt_s)?) {
        let raw_a = emitExprToOwned(cg, if_e.alt)?;
        alt_s.appendSlice(raw_a.asSlice())?;
    }
    cg.popScope();

    out.appendFmt("(if ({s})", .{test_s.asSlice()})?;
    if (has_cap) {
        if (if_e.is_ptr_capture) {
            out.appendFmt(" |*{s}|", .{cap_zig.asSlice()})?;
        } else {
            out.appendFmt(" |{s}|", .{cap_zig.asSlice()})?;
        }
    }
    out.appendFmt(" {s} else {s})", .{ cons_s.asSlice(), alt_s.asSlice() })?;
    return true;
}

pub fn emitExprControl(
    cg: *Codegen,
    expr_id: ExprId,
    out: *OwnedBytes,
): RaiiColError!void {
    if (expr_id == NO_NODE) {
        out.appendByte('0')?;
        return;
    }
    switch (cg.pool.getExpr(expr_id)) {
        .OptMember => |mid| {
            const mem = cg.pool.getMemberExpr(mid);
            let obj_code = emitExprToOwned(cg, mem.obj)?;
            const raw_prop = cg.astIdentText(mem.prop);
            let prop_buf = OwnedBytes.init(cg.alloc);
            if (std.mem.eql(u8, raw_prop, "length")) {
                prop_buf.appendSlice("len")?;
            } else {
                appendEscapedZigIdent(&prop_buf, raw_prop)?;
            }
            const id = cg.nextLambda();
            out.appendFmt(
                "(blk_om_{d}: {{ const __o_{d} = {s}; const __R_{d} = CpOptType(@TypeOf(cp_opt_unwrap(__o_{d}).{s})); if (cp_opt_is_null(__o_{d})) break :blk_om_{d} @as(__R_{d}, null); break :blk_om_{d} @as(__R_{d}, cp_opt_unwrap(__o_{d}).{s}); }})",
                .{ id, id, obj_code.asSlice(), id, id, prop_buf.asSlice(), id, id, id, id, id, id, prop_buf.asSlice() },
            )?;
        },
        .OptCall => |call| {
            let mem_id: u32 = NO_NODE;
            if (call.callee != NO_NODE) {
                switch (cg.pool.getExpr(call.callee)) {
                    .OptMember => |m| { mem_id = m; },
                    .Member => |m| { mem_id = m; },
                    else => {},
                }
            }
            if (mem_id == NO_NODE) {
                out.appendSlice("null")?;
                return;
            }
            const mem = cg.pool.getMemberExpr(mem_id);
            let obj_code = emitExprToOwned(cg, mem.obj)?;
            let prop_buf = OwnedBytes.init(cg.alloc);
            appendEscapedZigIdent(&prop_buf, cg.astIdentText(mem.prop))?;
            let args_buf = OwnedBytes.init(cg.alloc);
            const aids = cg.pool.getIdSlice(call.args);
            let i: usize = 0;
            while (i < aids.len) : (i += 1) {
                if (i > 0) args_buf.appendSlice(", ")?;
                let a = emitExprToOwned(cg, aids[i])?;
                args_buf.appendSlice(a.asSlice())?;
            }
            const id = cg.nextLambda();
            out.appendFmt(
                "(blk_oc_{d}: {{ const __o_{d} = {s}; const __R_{d} = CpOptType(@TypeOf(cp_opt_unwrap(__o_{d}).{s}({s}))); if (cp_opt_is_null(__o_{d})) break :blk_oc_{d} @as(__R_{d}, null); break :blk_oc_{d} @as(__R_{d}, cp_opt_unwrap(__o_{d}).{s}({s})); }})",
                .{
                    id, id, obj_code.asSlice(), id, id, prop_buf.asSlice(), args_buf.asSlice(),
                    id, id, id, id, id, id, prop_buf.asSlice(), args_buf.asSlice(),
                },
            )?;
        },
        .Match => |mid| {
            emitMatchExpr(cg, mid, out)?;
        },
        .If => |if_id| {
            const if_e = cg.pool.getIfExpr(if_id);
            let nn_vars = ManagedVec<CgStr>.init(cg.alloc);
            let in_vars = ManagedVec<CgStr>.init(cg.alloc);
            extractNotNullVars(cg, if_e.cond, &nn_vars)?;
            extractIsNullVars(cg, if_e.cond, &in_vars)?;

            let test_s = if (if_e.is_ptr_capture) emitLvalueExpr(cg, if_e.cond)? else emitExprToOwned(cg, if_e.cond)?;

            cg.pushScope()?;
            let ni: usize = 0;
            while (ni < nn_vars.len) : (ni += 1) {
                cg.markNarrowedNull(cg.strSlice(nn_vars.items[ni]))?;
            }
            let cap_zig = OwnedBytes.init(cg.alloc);
            let has_cap = false;
            let cap_sym_tracked: []const u8 = "";
            if (cap := if_e.capture) {
                has_cap = true;
                const csym = cg.astIdentText(cap);
                cg.setLocalZigType(csym, "anytype")?;
                cg.block_locals.put(csym, 1)?;
                cap_sym_tracked = csym;
                if (std.mem.eql(u8, csym, "_")) {
                    cap_zig.appendByte('_')?;
                } else {
                    let bn = cg.bindLocalZigName(csym)?;
                    cap_zig.appendSlice(bn.asSlice())?;
                }
            }
            let cons_s = emitExprToOwned(cg, if_e.cons)?;
            if (cap_sym_tracked.len > 0) {
                * = cg.block_locals.remove(cap_sym_tracked);
            }
            cg.popScope();

            let alt_s = OwnedBytes.init(cg.alloc);
            if (if_e.alt != NO_NODE) {
                cg.pushScope()?;
                let ii: usize = 0;
                while (ii < in_vars.len) : (ii += 1) {
                    cg.markNarrowedNull(cg.strSlice(in_vars.items[ii]))?;
                }
                let a_buf = emitExprToOwned(cg, if_e.alt)?;
                alt_s.appendSlice(a_buf.asSlice())?;
                cg.popScope();
            } else {
                alt_s.appendSlice("null")?;
            }

            if (if_e.is_comptime) {
                out.appendFmt("(if (comptime {s})", .{test_s.asSlice()})?;
            } else {
                out.appendFmt("(if ({s})", .{test_s.asSlice()})?;
            }
            if (has_cap) {
                if (if_e.is_ptr_capture) {
                    out.appendFmt(" |*{s}|", .{cap_zig.asSlice()})?;
                } else {
                    out.appendFmt(" |{s}|", .{cap_zig.asSlice()})?;
                }
            }
            out.appendFmt(" {s} else {s})", .{ cons_s.asSlice(), alt_s.asSlice() })?;
        },
        .New => |call| {
            emitNewExpr(cg, call.callee, call.args, call.span, out)?;
        },
        .Await => |inner| {
            emitAwaitExpr(cg, inner, out)?;
        },
        .Member => |mid| {
            emitMemberExpr(cg, mid, out)?;
        },
        .Arrow => |aid| {
            emitArrowExpr(cg, aid, out)?;
        },
        .Unsafe => |b| {
            const lbl_id = cg.nextTmp();
            let lbl = OwnedBytes.init(cg.alloc);
            lbl.appendFmt("blk_u_{d}", .{lbl_id})?;
            emitBlockExprInto(cg, b, lbl.asSlice(), false, out)?;
        },
        .ComptimeExpr => |e| {
            if (cg.is_comptime) {
                let ec = emitExprToOwned(cg, e)?;
                out.appendSlice(ec.asSlice())?;
            } else {
                const saved_ct = cg.is_comptime;
                cg.is_comptime = true;
                let ec = emitExprToOwned(cg, e)?;
                cg.is_comptime = saved_ct;
                out.appendFmt("(comptime {s})", .{ec.asSlice()})?;
            }
        },
        .Comptime => |b| {
            const lbl_id = cg.nextTmp();
            let lbl = OwnedBytes.init(cg.alloc);
            lbl.appendFmt("blk_ct_{d}", .{lbl_id})?;
            const saved_sm = cg.is_state_machine;
            const saved_ct = cg.is_comptime;
            cg.is_state_machine = false;
            cg.is_comptime = true;
            out.appendSlice("comptime ")?;
            emitBlockExprInto(cg, b, lbl.asSlice(), false, out)?;
            cg.is_state_machine = saved_sm;
            cg.is_comptime = saved_ct;
        },
        .Arena => |b| {
            const arena_id = cg.nextTmp();
            let blk_label = OwnedBytes.init(cg.alloc);
            blk_label.appendFmt("blk_arena_{d}", .{arena_id})?;
            let arena_var = OwnedBytes.init(cg.alloc);
            arena_var.appendFmt("__arena_{d}", .{arena_id})?;
            let alloc_var = OwnedBytes.init(cg.alloc);
            alloc_var.appendFmt("__arena_alloc_{d}", .{arena_id})?;

            const case_start = cg.current_case_content.content.len;
            const case_nl = cg.current_case_content.newline_count;

            let line1 = OwnedBytes.init(cg.alloc);
            line1.appendFmt("var {s} = std.heap.ArenaAllocator.init(std.heap.page_allocator);", .{arena_var.asSlice()})?;
            cg.writeToCase(line1.asSlice())?;

            let line2 = OwnedBytes.init(cg.alloc);
            line2.appendFmt("defer {s}.deinit();", .{arena_var.asSlice()})?;
            cg.writeToCase(line2.asSlice())?;

            let line3 = OwnedBytes.init(cg.alloc);
            line3.appendFmt("const {s} = {s}.allocator(); _ = &{s};", .{ alloc_var.asSlice(), arena_var.asSlice(), alloc_var.asSlice() })?;
            cg.writeToCase(line3.asSlice())?;

            cg.arena_allocator_stack.push(cg.internStr(alloc_var.asSlice())?)?;
            const sids = cg.pool.getIdSlice(b.body);
            if (sids.len == 0) {
                let brk = OwnedBytes.init(cg.alloc);
                brk.appendFmt("break :{s} {{}};", .{blk_label.asSlice()})?;
                cg.writeToCase(brk.asSlice())?;
            } else {
                let idx: usize = 0;
                while (idx < sids.len) : (idx += 1) {
                    if (idx + 1 == sids.len) {
                        switch (cg.pool.getStmt(sids[idx])) {
                            .Expr => |e| {
                                let ec = emitExprToOwned(cg, e)?;
                                let brk = OwnedBytes.init(cg.alloc);
                                brk.appendFmt("break :{s} {s};", .{ blk_label.asSlice(), ec.asSlice() })?;
                                cg.writeToCase(brk.asSlice())?;
                            },
                            else => {
                                emitStmt(cg, sids[idx])?;
                                let brk = OwnedBytes.init(cg.alloc);
                                brk.appendFmt("break :{s} {{}};", .{blk_label.asSlice()})?;
                                cg.writeToCase(brk.asSlice())?;
                            },
                        }
                    } else {
                        emitStmt(cg, sids[idx])?;
                    }
                }
            }
            if (cg.arena_allocator_stack.len > 0) {
                cg.arena_allocator_stack.len -= 1;
            }
            out.appendFmt("({s}: {{\n{s}\n}})", .{
                blk_label.asSlice(),
                cg.current_case_content.asSlice()[case_start..],
            })?;
            cg.current_case_content.content.truncate(case_start);
            cg.current_case_content.newline_count = case_nl;
        },
        else => {
            out.appendByte('0')?;
        },
    }
}

fn emitBlockExprInto(
    cg: *Codegen,
    b: BlockStmt,
    lbl: []const u8,
    emit_void_tail: bool,
    out: *OwnedBytes,
): RaiiColError!void {
    const case_start = cg.current_case_content.content.len;
    const case_nl = cg.current_case_content.newline_count;
    const sids = cg.pool.getIdSlice(b.body);
    let idx: usize = 0;
    while (idx < sids.len) : (idx += 1) {
        if (idx + 1 == sids.len) {
            switch (cg.pool.getStmt(sids[idx])) {
                .Expr => |e| {
                    let ec = emitExprToOwned(cg, e)?;
                    let brk = OwnedBytes.init(cg.alloc);
                    brk.appendFmt("break :{s} {s};", .{ lbl, ec.asSlice() })?;
                    cg.writeToCase(brk.asSlice())?;
                },
                else => {
                    emitStmt(cg, sids[idx])?;
                    if (emit_void_tail) {
                        let brk = OwnedBytes.init(cg.alloc);
                        brk.appendFmt("break :{s} {{}};", .{lbl})?;
                        cg.writeToCase(brk.asSlice())?;
                    }
                },
            }
        } else {
            emitStmt(cg, sids[idx])?;
        }
    }
    out.appendFmt("({s}: {{\n{s}\n}})", .{ lbl, cg.current_case_content.asSlice()[case_start..] })?;
    cg.current_case_content.content.truncate(case_start);
    cg.current_case_content.newline_count = case_nl;
}

fn emitNewExpr(
    cg: *Codegen,
    callee: ExprId,
    args_range: IdRange,
    span: Span,
    out: *OwnedBytes,
): RaiiColError!void {
    let raw_class_name: []const u8 = "Unknown";
    if (callee != NO_NODE) {
        switch (cg.pool.getExpr(callee)) {
            .Ident => |id| { raw_class_name = cg.astIdentText(id); },
            else => {},
        }
    }
    let class_name_buf = OwnedBytes.init(cg.alloc);
    mapTypeName(cg, raw_class_name, &class_name_buf)?;
    const class_name = class_name_buf.asSlice();
    const base_name = splitBeforeGenericOrCall(raw_class_name);
    if (cid := cg.class_defs.get(base_name)) {
        if (cg.pool.getClass(cid).is_static) {
            let msg = OwnedBytes.init(cg.alloc);
            msg.appendFmt("Cannot instantiate static class or struct '{s}' with 'new'", .{raw_class_name})?;
            cg.reportErrorAt(span, msg.asSlice())?;
        }
    }
    const aids = cg.pool.getIdSlice(args_range);
    if (std.mem.eql(u8, class_name, "Error")) {
        let code = if (aids.len > 0) emitExprToOwned(cg, aids[0])? else OwnedBytes.fromSlice(cg.alloc, "0")?;
        let msg = if (aids.len > 1) emitExprToOwned(cg, aids[1])? else OwnedBytes.fromSlice(cg.alloc, "\"\"")?;
        out.appendFmt("Error.init({s}, {s})", .{ code.asSlice(), msg.asSlice() })?;
        return;
    }

    let init_params = ManagedVec<u32>.init(cg.alloc);
    const lm_opt = lookupMethod(cg, base_name, "init")?;
    if (lm := lm_opt) {
        const pids = cg.pool.getIdSlice(lm.params);
        let pi: usize = 0;
        while (pi < pids.len) : (pi += 1) {
            const p = cg.pool.getParam(pids[pi]);
            const nm = cg.astIdentText(p.ident);
            if (!std.mem.eql(u8, nm, "this") && !std.mem.eql(u8, nm, "_") && !std.mem.eql(u8, nm, "self")) {
                init_params.push(pids[pi])?;
            }
        }
    }

    let args_buf = OwnedBytes.init(cg.alloc);
    let idx: usize = 0;
    while (idx < aids.len) : (idx += 1) {
        if (idx > 0) args_buf.appendSlice(", ")?;
        const arg = aids[idx];
        let arg_is_move = false;
        if (idx < init_params.len) {
            const p = cg.pool.getParam(init_params.items[idx]);
            if (p.is_move) arg_is_move = true;
        }
        let gen_arg = emitExprToOwned(cg, arg)?;
        if (arg_is_move && arg != NO_NODE) {
            switch (cg.pool.getExpr(arg)) {
                .Ident => |aid| {
                    const asym = cg.astIdentText(aid);
                    cg.markMoved(asym)?;
                    if (!cg.is_state_machine && cg.drop_flag_vars.contains(asym)) {
                        args_buf.appendFmt("(blk_arg: {{ __{s}_moved = true; break :blk_arg {s}; }})", .{ asym, gen_arg.asSlice() })?;
                    } else {
                        args_buf.appendSlice(gen_arg.asSlice())?;
                    }
                },
                else => args_buf.appendSlice(gen_arg.asSlice())?,
            }
        } else {
            args_buf.appendSlice(gen_arg.asSlice())?;
        }
    }

    const blk_id = cg.nextTmp();
    if (args_buf.isEmpty()) {
        out.appendFmt(
            "(blk_new_{d}: {{ const _obj = {s}._create({s}) catch unreachable; if (@hasDecl({s}, \"init\")) {{ if (@typeInfo(@TypeOf({s}.init)).@\"fn\".param_types.len == 1) {{ const RType = @typeInfo(@TypeOf({s}.init)).@\"fn\".return_type.?; if (@typeInfo(RType) == .error_union) {{ _obj.init() catch unreachable; }} else {{ _obj.init(); }} }} }} break :blk_new_{d} _obj; }})",
            .{ blk_id, class_name, cg.currentAllocator(), class_name, class_name, class_name, blk_id },
        )?;
    } else {
        out.appendFmt(
            "(blk_new_{d}: {{ const _obj = {s}._create({s}) catch unreachable; if (@hasDecl({s}, \"init\")) {{ const RType = @typeInfo(@TypeOf({s}.init)).@\"fn\".return_type.?; if (@typeInfo(RType) == .error_union) {{ _obj.init({s}) catch unreachable; }} else {{ _obj.init({s}); }} }} break :blk_new_{d} _obj; }})",
            .{ blk_id, class_name, cg.currentAllocator(), class_name, class_name, args_buf.asSlice(), args_buf.asSlice(), blk_id },
        )?;
    }
}

fn emitAwaitExpr(
    cg: *Codegen,
    inner: ExprId,
    out: *OwnedBytes,
): RaiiColError!void {
    if (inner == NO_NODE) {
        out.appendByte('0')?;
        return;
    }
    switch (cg.pool.getExpr(inner)) {
        .Call => |call| {
            const aids = cg.pool.getIdSlice(call.args);
            if (cg.is_state_machine && call.callee != NO_NODE) {
                switch (cg.pool.getExpr(call.callee)) {
                    .Ident => |id| {
                        const sym = cg.astIdentText(id);
                        if (std.mem.eql(u8, sym, "join") || std.mem.eql(u8, sym, "@task_join")) {
                            const next_pc = cg.pc_counter + 1;
                            let cur_fn = OwnedBytes.init(cg.alloc);
                            if (!cg.current_class_name.isEmpty()) {
                                cur_fn.appendFmt("{s}.{s}", .{ cg.strSlice(cg.current_class_name), cg.strSlice(cg.current_fn_zig_name) })?;
                            } else {
                                cur_fn.appendSlice(cg.strSlice(cg.current_zig_fn_name))?;
                            }
                            let reg_tasks = OwnedBytes.init(cg.alloc);
                            let idx: usize = 0;
                            while (idx < aids.len) : (idx += 1) {
                                let ac = emitExprToOwned(cg, aids[idx])?;
                                reg_tasks.appendFmt(
                                    "const __t{d}: *CpTask = @ptrCast(@alignCast({s})); __t{d}.lock.acquire(); if (__t{d}.state == 2) {{ const __res{d} = __t{d}.base.await_result orelse Message{{ .string = \"\" }}; __t{d}.lock.release(); barrier.on_task_done({d}, __res{d}); }} else {{ __t{d}.join_barrier = barrier; __t{d}.join_idx = {d}; __t{d}.lock.release(); }} ",
                                    .{ idx, ac.asSlice(), idx, idx, idx, idx, idx, idx, idx, idx, idx, idx, idx },
                                )?;
                            }
                            let logic = OwnedBytes.init(cg.alloc);
                            logic.appendFmt(
                                "const barrier = JoinBarrier.init(ctx.arena.?.allocator(), {d}) catch unreachable; barrier.waiter_ctx = @ptrCast(ctx); barrier.waiter_fn = @ptrCast(&{s}); {s} ctx.pc = {d}; if (barrier.finish_setup_and_should_suspend()) return; continue;",
                                .{ aids.len, cur_fn.asSlice(), reg_tasks.asSlice(), next_pc },
                            )?;
                            cg.writeToCase(logic.asSlice())?;
                            * = advanceState(cg)?;
                            out.appendSlice("ctx.await_result")?;
                            return;
                        }
                    },
                    else => {},
                }

                // Check if non-async / local call
                let is_non_async = false;
                switch (cg.pool.getExpr(call.callee)) {
                    .Ident => |id| {
                        const sym = cg.astIdentText(id);
                        const sig_async = if (fid := cg.fn_sigs.get(sym)) cg.pool.getFunc(fid).is_async else false;
                        is_non_async = cg.locals.contains(sym) || !sig_async;
                    },
                    .Member => |mid| {
                        const mem = cg.pool.getMemberExpr(mid);
                        let obj_ty = inferZigExprType(cg, mem.obj)?;
                        let base = obj_ty.asSlice();
                        while (base.len > 0 && base[0] == '*') base = base[1..];
                        if (std.mem.startsWith(u8, base, "const ")) base = base[6..];
                        let valid = base.len > 0 && (isAsciiAlpha(base[0]) || base[0] == '_');
                        let bi: usize = 0;
                        while (valid && bi < base.len) : (bi += 1) {
                            if (!isAsciiAlnum(base[bi]) && base[bi] != '_') valid = false;
                        }
                        const is_prim = std.mem.eql(u8, base, "anytype")
                            || std.mem.eql(u8, base, "anyopaque")
                            || std.mem.eql(u8, base, "void")
                            || std.mem.eql(u8, base, "bool")
                            || std.mem.eql(u8, base, "i32")
                            || std.mem.eql(u8, base, "u32")
                            || std.mem.eql(u8, base, "i64")
                            || std.mem.eql(u8, base, "u64")
                            || std.mem.eql(u8, base, "usize")
                            || std.mem.eql(u8, base, "isize")
                            || std.mem.eql(u8, base, "f32")
                            || std.mem.eql(u8, base, "f64");
                        is_non_async = !valid || is_prim;
                    },
                    else => {},
                }
                if (is_non_async) {
                    let res = emitExprToOwned(cg, inner)?;
                    out.appendSlice(res.asSlice())?;
                    return;
                }

                let callee_init = OwnedBytes.init(cg.alloc);
                let callee_fn = OwnedBytes.init(cg.alloc);
                let args_str = OwnedBytes.init(cg.alloc);
                switch (cg.pool.getExpr(call.callee)) {
                    .Ident => |id| {
                        const s = cg.astIdentText(id);
                        callee_init.appendSlice(s)?;
                        callee_fn.appendSlice(s)?;
                    },
                    .Member => |mid| {
                        const mem = cg.pool.getMemberExpr(mid);
                        let ot = inferZigExprType(cg, mem.obj)?;
                        let base = ot.asSlice();
                        while (base.len > 0 && base[0] == '*') base = base[1..];
                        const ps = cg.astIdentText(mem.prop);
                        callee_init.appendFmt("{s}.{s}_{s}", .{ base, base, ps })?;
                        callee_fn.appendFmt("{s}.{s}", .{ base, ps })?;
                        let oc = emitExprToOwned(cg, mem.obj)?;
                        args_str.appendFmt(", {s}", .{oc.asSlice()})?;
                    },
                    else => {
                        callee_init.appendSlice("Unknown")?;
                        callee_fn.appendSlice("Unknown")?;
                    },
                }
                let i: usize = 0;
                while (i < aids.len) : (i += 1) {
                    let a = emitExprToOwned(cg, aids[i])?;
                    args_str.appendFmt(", {s}", .{a.asSlice()})?;
                }
                const next_pc = cg.pc_counter + 1;
                let cur_fn = OwnedBytes.init(cg.alloc);
                if (!cg.current_class_name.isEmpty()) {
                    cur_fn.appendFmt("{s}.{s}", .{ cg.strSlice(cg.current_class_name), cg.strSlice(cg.current_fn_zig_name) })?;
                } else {
                    cur_fn.appendSlice(cg.strSlice(cg.current_zig_fn_name))?;
                }
                let logic = OwnedBytes.init(cg.alloc);
                logic.appendFmt(
                    "const child_ctx = {s}_init(ctx.arena.?, @ptrCast(ctx), @ptrCast(&{s}){s}); schedule(@ptrCast(&{s}), @ptrCast(child_ctx)); ctx.pc = {d}; return;",
                    .{ callee_init.asSlice(), cur_fn.asSlice(), args_str.asSlice(), callee_fn.asSlice(), next_pc },
                )?;
                cg.writeToCase(logic.asSlice())?;
                * = advanceState(cg)?;

                let inf_buf = inferZigExprType(cg, inner)?;
                const inf = inf_buf.asSlice();
                if (std.mem.eql(u8, inf, "void")) {
                    out.appendSlice("(blk: { break :blk {}; })")?;
                } else if (std.mem.eql(u8, inf, "[]const u8")) {
                    out.appendSlice("ctx.await_result.?.string")?;
                } else if (std.mem.eql(u8, inf, "i32") || std.mem.eql(u8, inf, "usize") || std.mem.eql(u8, inf, "u32")) {
                    out.appendFmt("@as({s}, @intCast(ctx.await_result.?.int))", .{inf})?;
                } else if (inf.len > 0 && inf[0] == '*') {
                    out.appendFmt("@as({s}, @ptrCast(@alignCast(ctx.await_result.?.any)))", .{inf})?;
                } else if (std.mem.startsWith(u8, inf, "struct {")) {
                    out.appendFmt("@as(*{s}, @ptrCast(@alignCast(ctx.await_result.?.any))).*", .{inf})?;
                } else {
                    out.appendSlice("ctx.await_result")?;
                }
                return;
            }
            let res = emitExprToOwned(cg, inner)?;
            out.appendSlice(res.asSlice())?;
        },
        .Builtin => {
            let res = emitExprToOwned(cg, inner)?;
            out.appendSlice(res.asSlice())?;
        },
        else => {
            if (cg.is_state_machine) {
                let task_code = emitExprToOwned(cg, inner)?;
                const next_pc = cg.pc_counter + 1;
                let cur_fn = OwnedBytes.init(cg.alloc);
                if (!cg.current_class_name.isEmpty()) {
                    cur_fn.appendFmt("{s}.{s}", .{ cg.strSlice(cg.current_class_name), cg.strSlice(cg.current_fn_zig_name) })?;
                } else {
                    cur_fn.appendSlice(cg.strSlice(cg.current_zig_fn_name))?;
                }
                let logic = OwnedBytes.init(cg.alloc);
                logic.appendFmt(
                    "const __single_task: *CpTask = @ptrCast(@alignCast({s})); __single_task.lock.acquire(); if (__single_task.state == 2) {{ ctx.await_result = __single_task.base.await_result; const __th_det = __single_task.os_thread; __single_task.os_thread = null; __single_task.lock.release(); if (__th_det) |__th| {{ __th.detach(); }} ctx.pc = {d}; continue; }} else {{ __single_task.waiter_ctx = @ptrCast(ctx); __single_task.waiter_fn = @ptrCast(&{s}); ctx.pc = {d}; __single_task.lock.release(); return; }}",
                    .{ task_code.asSlice(), next_pc, cur_fn.asSlice(), next_pc },
                )?;
                cg.writeToCase(logic.asSlice())?;
                * = advanceState(cg)?;
                out.appendSlice("ctx.await_result")?;
            } else {
                let res = emitExprToOwned(cg, inner)?;
                out.appendSlice(res.asSlice())?;
            }
        },
    }
}

fn emitMemberExpr(
    cg: *Codegen,
    mid: u32,
    out: *OwnedBytes,
): RaiiColError!void {
    const member = cg.pool.getMemberExpr(mid);
    const prop_sym = cg.astIdentText(member.prop);
    const is_call_callee = cg.in_call_callee;
    cg.in_call_callee = false;
    const is_lvalue = cg.in_lvalue;

    if (cg.isTestingAllocatorMember(mid)) {
        out.appendSlice("(if (@import(\"builtin\").is_test) std.testing.allocator else std.heap.page_allocator)")?;
        return;
    }

    if (member.obj != NO_NODE) {
        switch (cg.pool.getExpr(member.obj)) {
            .Ident => |id| {
                const sym = cg.astIdentText(id);
                if (std.mem.eql(u8, sym, "error") && prop_sym.len > 0 && isAsciiUpper(prop_sym[0])) {
                    out.appendFmt("error.{s}", .{prop_sym})?;
                    return;
                }
                if (std.mem.eql(u8, sym, "Math")) {
                    if (std.mem.eql(u8, prop_sym, "PI")) {
                        out.appendSlice("@import(\"std\").math.pi")?;
                        return;
                    }
                    if (std.mem.eql(u8, prop_sym, "E")) {
                        out.appendSlice("@import(\"std\").math.e")?;
                        return;
                    }
                }
                const resolved_sym = resolveTypeAliasSym(cg, sym);
                const eid_opt = cg.enum_defs.get(sym) orelse cg.enum_defs.get(resolved_sym);
                if (eid := eid_opt) {
                    const en = cg.pool.getEnum(eid);
                    const vids = cg.pool.getIdSlice(en.variants);
                    let is_pure = true;
                    let is_variant = false;
                    let vi: usize = 0;
                    while (vi < vids.len) : (vi += 1) {
                        const v = cg.pool.getEnumVariant(vids[vi]);
                        if (v.fields != null || v.tuple_type != NO_NODE || v.from_err != null) is_pure = false;
                        if (std.mem.eql(u8, cg.astIdentText(v.ident), prop_sym)) is_variant = true;
                    }
                    if (is_pure || is_call_callee || !is_variant) {
                        out.appendFmt("{s}.{s}", .{ sym, prop_sym })?;
                    } else {
                        out.appendFmt("{s}{{ .{s} = {{}} }}", .{ sym, prop_sym })?;
                    }
                    return;
                }
                if (cg.error_sets.contains(sym)) {
                    out.appendFmt("{s}.{s}", .{ sym, prop_sym })?;
                    return;
                }
                if (std.mem.indexOfScalar(u8, sym, '<') != null && sym[sym.len - 1] == '>') {
                    mapTypeName(cg, sym, out)?;
                    out.appendFmt(".{s}", .{cg.astIdentText(member.prop)})?;
                    return;
                }
            },
            .Member => |omid| {
                if (!is_call_callee) {
                    const outer_mem = cg.pool.getMemberExpr(omid);
                    const ename = cg.astIdentText(outer_mem.prop);
                    const resolved_e = resolveTypeAliasSym(cg, ename);
                    const eid_opt = cg.enum_defs.get(ename) orelse cg.enum_defs.get(resolved_e);
                    if (eid := eid_opt) {
                        const en = cg.pool.getEnum(eid);
                        const vids = cg.pool.getIdSlice(en.variants);
                        let is_pure = true;
                        let is_variant = false;
                        let vi: usize = 0;
                        while (vi < vids.len) : (vi += 1) {
                            const v = cg.pool.getEnumVariant(vids[vi]);
                            if (v.fields != null || v.tuple_type != NO_NODE || v.from_err != null) is_pure = false;
                            if (std.mem.eql(u8, cg.astIdentText(v.ident), prop_sym)) is_variant = true;
                        }
                        if (!is_pure && is_variant) {
                            let oc = emitExprToOwned(cg, member.obj)?;
                            out.appendFmt("{s}{{ .{s} = {{}} }}", .{ oc.asSlice(), cg.astIdentText(member.prop) })?;
                            return;
                        }
                    }
                }
            },
            .OptMember, .OptCall => {
                let obj_code = emitExprToOwned(cg, member.obj)?;
                const opt_prop_sym = cg.astIdentText(member.prop);
                let prop_buf = OwnedBytes.init(cg.alloc);
                if (std.mem.eql(u8, opt_prop_sym, "length")) {
                    prop_buf.appendSlice("len")?;
                } else {
                    appendEscapedZigIdent(&prop_buf, opt_prop_sym)?;
                }
                const id = cg.nextLambda();
                out.appendFmt(
                    "(blk_om_{d}: {{ const __o_{d} = {s}; const __R_{d} = CpOptType(@TypeOf(cp_opt_unwrap(__o_{d}).{s})); if (cp_opt_is_null(__o_{d})) break :blk_om_{d} @as(__R_{d}, null); break :blk_om_{d} @as(__R_{d}, cp_opt_unwrap(__o_{d}).{s}); }})",
                    .{ id, id, obj_code.asSlice(), id, id, prop_buf.asSlice(), id, id, id, id, id, id, prop_buf.asSlice() },
                )?;
                return;
            },
            else => {},
        }
    }

    let raw_obj = emitExprToOwned(cg, member.obj)?;
    let obj_buf = OwnedBytes.init(cg.alloc);
    wrapReceiverIfNeeded(cg, member.obj, raw_obj.asSlice(), &obj_buf)?;
    const obj = obj_buf.asSlice();

    const cp_ty = inferCpType(cg, member.obj)?;
    let obj_ty_buf = inferZigExprType(cg, member.obj)?;
    const obj_ty = obj_ty_buf.asSlice();

    // Refresh `prop_sym` after `emitExprToOwned`/`inferCpType` because `cg.pool.string_pool`
    // may have grown and reallocated while emitting or inferring `member.obj`.
    const prop_sym_fresh = cg.astIdentText(member.prop);
    const is_arr_or_str = cp_ty != NO_NODE && switch (cg.pool.getType(cp_ty)) {
        .String, .Array, .FixedArray => true,
        else => false,
    };
    const eff_prop: []const u8 = if (is_arr_or_str && std.mem.eql(u8, prop_sym_fresh, "length")) "len" else prop_sym_fresh;
    let safe_prop = OwnedBytes.init(cg.alloc);
    appendEscapedZigIdent(&safe_prop, eff_prop)?;

    const is_guard = std.mem.indexOf(u8, obj_ty, "LockGuard(") != null
        || std.mem.indexOf(u8, obj_ty, "ReadGuard(") != null
        || std.mem.indexOf(u8, obj_ty, "WriteGuard(") != null;
    if (is_guard && !std.mem.eql(u8, eff_prop, "release") && !std.mem.eql(u8, eff_prop, "unlock")) {
        if (obj_ty.len > 0 && obj_ty[0] == '?') {
            out.appendFmt("({s}).?.data.{s}", .{ obj, safe_prop.asSlice() })?;
        } else {
            out.appendFmt("{s}.data.{s}", .{ obj, safe_prop.asSlice() })?;
        }
        return;
    }

    let is_struct_or_class = false;
    let is_enum = false;
    if (cp_ty != NO_NODE) {
        let cur = cp_ty;
        let g: usize = 0;
        while (cur != NO_NODE && g < 12) : (g += 1) {
            switch (cg.pool.getType(cur)) {
                .BorrowType => |bt| { cur = bt.inner; },
                .RawPtr => |rp| { cur = rp.inner; },
                .Optional => |inner| { cur = inner; },
                else => break,
            }
        }
        if (cur != NO_NODE) {
            switch (cg.pool.getType(cur)) {
                .Ref => |id| {
                    const sym = cg.astIdentText(id);
                    is_struct_or_class = cg.class_defs.contains(sym);
                    is_enum = cg.enum_defs.contains(sym);
                },
                else => {},
            }
        }
    }

    if (!is_struct_or_class && !is_call_callee) {
        if (is_enum && std.mem.eql(u8, prop_sym_fresh, "name")) {
            if (obj_ty.len > 0 && obj_ty[0] == '*' && !std.mem.startsWith(u8, obj_ty, "[*")) {
                out.appendFmt("@tagName({s}.*)", .{obj})?;
            } else {
                out.appendFmt("@tagName({s})", .{obj})?;
            }
            return;
        }
        if (is_enum && std.mem.eql(u8, prop_sym_fresh, "value")) {
            if (obj_ty.len > 0 && obj_ty[0] == '*' && !std.mem.startsWith(u8, obj_ty, "[*")) {
                out.appendFmt("@intFromEnum({s}.*)", .{obj})?;
            } else {
                out.appendFmt("@intFromEnum({s})", .{obj})?;
            }
            return;
        }
        if (!is_lvalue) {
            if (std.mem.eql(u8, prop_sym_fresh, "name")) {
                out.appendFmt(
                    "(if (@typeInfo(@TypeOf({s})) == .@\"enum\" or @typeInfo(@TypeOf({s})) == .@\"union\") @tagName({s}) else if (@typeInfo(@TypeOf({s})) == .pointer and @typeInfo(@TypeOf({s})).pointer.size == .one and (@typeInfo(@typeInfo(@TypeOf({s})).pointer.child) == .@\"enum\" or @typeInfo(@typeInfo(@TypeOf({s})).pointer.child) == .@\"union\")) @tagName({s}.*) else {s}.name)",
                    .{ obj, obj, obj, obj, obj, obj, obj, obj, obj },
                )?;
                return;
            }
            if (std.mem.eql(u8, prop_sym_fresh, "value")) {
                out.appendFmt(
                    "(if (@typeInfo(@TypeOf({s})) == .@\"enum\") @intFromEnum({s}) else {s}.value)",
                    .{ obj, obj, obj },
                )?;
                return;
            }
        }
    }

    const is_cstr = (cp_ty != NO_NODE && switch (cg.pool.getType(cp_ty)) { .CStr => true, else => false })
        || std.mem.indexOf(u8, obj_ty, "[*:0]") != null;
    if (is_cstr && (std.mem.eql(u8, prop_sym_fresh, "len") || std.mem.eql(u8, prop_sym_fresh, "length"))) {
        out.appendFmt("std.mem.span({s}).len", .{obj})?;
        return;
    }

    if (obj_ty.len > 0 && obj_ty[0] == '?') {
        out.appendFmt("({s}).?.{s}", .{ obj, safe_prop.asSlice() })?;
    } else if (std.mem.startsWith(u8, obj_ty, "*[]")) {
        out.appendFmt("{s}.*.{s}", .{ obj, safe_prop.asSlice() })?;
    } else {
        out.appendFmt("{s}.{s}", .{ obj, safe_prop.asSlice() })?;
    }
}

fn blockNeedsStateMachine(cg: *Codegen, b: BlockStmt): bool {
    const sids = cg.pool.getIdSlice(b.body);
    let i: usize = 0;
    while (i < sids.len) : (i += 1) {
        if (stmtNeedsStateMachine(cg, sids[i])) return true;
    }
    return false;
}

fn stmtNeedsStateMachine(cg: *Codegen, sid: StmtId): bool {
    if (sid == NO_NODE) return false;
    switch (cg.pool.getStmt(sid)) {
        .Spawn => return true,
        .Var => |vid| return exprNeedsStateMachine(cg, cg.pool.getVarDecl(vid).init_expr),
        .Expr => |e| return exprNeedsStateMachine(cg, e),
        .Return => |r| return exprNeedsStateMachine(cg, r.arg),
        .Block => |b| return blockNeedsStateMachine(cg, b),
        .UnsafeBlock => |b| return blockNeedsStateMachine(cg, b),
        .ArenaBlock => |b| return blockNeedsStateMachine(cg, b),
        .ComptimeBlock => |b| return blockNeedsStateMachine(cg, b),
        .Defer => |s| return stmtNeedsStateMachine(cg, s),
        .ErrDefer => |s| return stmtNeedsStateMachine(cg, s),
        .If => |if_id| {
            const ifs = cg.pool.getIfStmt(if_id);
            return exprNeedsStateMachine(cg, ifs.cond)
                || stmtNeedsStateMachine(cg, ifs.cons)
                || stmtNeedsStateMachine(cg, ifs.alt);
        },
        .While => |wid| {
            const w = cg.pool.getWhileStmt(wid);
            return exprNeedsStateMachine(cg, w.cond)
                || exprNeedsStateMachine(cg, w.continue_expr)
                || stmtNeedsStateMachine(cg, w.body);
        },
        .For => |fid| {
            const f = cg.pool.getForStmt(fid);
            return exprNeedsStateMachine(cg, f.expr) || stmtNeedsStateMachine(cg, f.body);
        },
        else => return false,
    }
}

fn exprNeedsStateMachine(cg: *Codegen, eid: ExprId): bool {
    if (eid == NO_NODE) return false;
    switch (cg.pool.getExpr(eid)) {
        .Await, .Receive => return true,
        .Builtin => |b| {
            const bn = cg.astStrText(b.name);
            return std.mem.eql(u8, bn, "@receive")
                || std.mem.eql(u8, bn, "@net_accept_async")
                || std.mem.eql(u8, bn, "@net_read_async")
                || std.mem.eql(u8, bn, "@net_write_async")
                || std.mem.eql(u8, bn, "@fs_read_async")
                || std.mem.eql(u8, bn, "@http_fetch")
                || std.mem.eql(u8, bn, "@yield_to_beam");
        },
        .Bin => |b| return exprNeedsStateMachine(cg, b.left) || exprNeedsStateMachine(cg, b.right),
        .Call => |c| {
            if (exprNeedsStateMachine(cg, c.callee)) return true;
            const aids = cg.pool.getIdSlice(c.args);
            let i: usize = 0;
            while (i < aids.len) : (i += 1) {
                if (exprNeedsStateMachine(cg, aids[i])) return true;
            }
            return false;
        },
        else => return false,
    }
}

fn extractLocalVarsToBuf(
    cg: *Codegen,
    b: BlockStmt,
    out: *OwnedBytes,
): RaiiColError!void {
    const sids = cg.pool.getIdSlice(b.body);
    let i: usize = 0;
    while (i < sids.len) : (i += 1) {
        switch (cg.pool.getStmt(sids[i])) {
            .Var => |vid| {
                const vd = cg.pool.getVarDecl(vid);
                if (vd.pat == NO_NODE) continue;
                switch (cg.pool.getPattern(vd.pat)) {
                    .Ident => |id| {
                        const sym_buf = OwnedBytes.fromSlice(cg.alloc, cg.astIdentText(id))?;
                        const sym = sym_buf.asSlice();
                        if (std.mem.eql(u8, sym, "_")) continue;
                        let ty_buf = inferZigType(cg, vd.ty, vd.init_expr)?;
                        const ty_str = ty_buf.asSlice();
                        const already = cg.locals.contains(sym);
                        cg.setLocalZigType(sym, ty_str)?;
                        if (vd.ty != NO_NODE) {
                            cg.setVarType(sym, vd.ty)?;
                        } else if (vd.init_expr != NO_NODE) {
                            const inf = inferCpType(cg, vd.init_expr)?;
                            if (inf != NO_NODE) cg.setVarType(sym, inf)?;
                        }
                        if (!already) {
                            const is_unbound = ty_str.len == 1 && isAsciiUpper(ty_str[0])
                                && !cg.class_defs.contains(ty_str)
                                && !cg.enum_defs.contains(ty_str)
                                && !cg.type_aliases.contains(ty_str);
                            out.appendSlice("    ")?;
                            appendEscapedZigIdent(out, sym)?;
                            out.appendSlice(": ")?;
                            if (std.mem.eql(u8, ty_str, "anytype") || is_unbound) {
                                out.appendSlice("Message")?;
                            } else if (ty_str.len > 0 && ty_str[0] == '!') {
                                out.appendFmt("anyerror!{s}", .{ty_str[1..]})?;
                            } else {
                                out.appendSlice(ty_str)?;
                            }
                            out.appendSlice(",\n")?;
                        }
                    },
                    else => {},
                }
            },
            else => {},
        }
    }
}

fn emitArrowExpr(
    cg: *Codegen,
    aid: u32,
    out: *OwnedBytes,
): RaiiColError!void {
    const arrow = cg.pool.getArrowExpr(aid);
    const lid = cg.nextLambda();
    let fn_name_buf = OwnedBytes.init(cg.alloc);
    fn_name_buf.appendFmt("lambda_{d}", .{lid})?;
    const fn_name = fn_name_buf.asSlice();
    let ctx_name_buf = OwnedBytes.init(cg.alloc);
    ctx_name_buf.appendFmt("{s}_Context", .{fn_name})?;
    const ctx_name = ctx_name_buf.asSlice();

    let fn_out = OwnedBytes.init(cg.alloc);
    fn_out.appendFmt(
        "const {s} = struct {{ pc: u32 = 0, _self: PID = undefined, _parent: ?*anyopaque = null, _parent_fn: ?*const fn(*anyopaque) anyerror!void = null, arena: ?*std.heap.ArenaAllocator = null, received_msg: ?Message = null, received_sender: ?PID = null, await_result: ?Message = null,\n",
        .{ctx_name},
    )?;

    // Compute captured variables
    let refs = ManagedStringMap<bool>.init(cg.alloc);
    switch (arrow.body) {
        .Expr => |e| findReferencedVarsInExpr(cg.pool, cg.source, e, &refs)?,
        .Block => |b| findReferencedVarsInBlock(cg.pool, cg.source, b, &refs)?,
    }
    switch (arrow.body) {
        .Expr => {},
        .Block => |b| {
            let decls = getDeclaredVarsInBlock(cg.alloc, cg.pool, cg.source, b)?;
            let di: usize = 0;
            while (di < decls.slotCount()) : (di += 1) {
                if (decls.isOccupied(di)) * = refs.remove(decls.keyAt(di));
            }
        },
    }
    const pids = cg.pool.getIdSlice(arrow.params);
    let pi: usize = 0;
    while (pi < pids.len) : (pi += 1) {
        switch (cg.pool.getPattern(pids[pi])) {
            .Ident => |pid| { * = refs.remove(cg.astIdentText(pid)); },
            else => {},
        }
    }

    let cap_names = ManagedVec<CgStr>.init(cg.alloc);
    let cap_tys = ManagedVec<CgStr>.init(cg.alloc);
    let ri: usize = 0;
    while (ri < refs.slotCount()) : (ri += 1) {
        if (!refs.isOccupied(ri)) continue;
        const r = refs.keyAt(ri);
        if (std.mem.eql(u8, r, "this") || std.mem.eql(u8, r, "_")) {
            if (sty := cg.getLocalZigType("self")) {
                let sty_copy = OwnedBytes.fromSlice(cg.alloc, sty)?;
                cap_names.push(cg.internStr("self")?)?;
                cap_tys.push(cg.internStr(sty_copy.asSlice())?)?;
            } else if (!cg.current_class_name.isEmpty()) {
                let pt = OwnedBytes.init(cg.alloc);
                pt.appendFmt("*{s}", .{cg.strSlice(cg.current_class_name)})?;
                cap_names.push(cg.internStr("self")?)?;
                cap_tys.push(cg.internStr(pt.asSlice())?)?;
            }
        } else if (lty := cg.getLocalZigType(r)) {
            if (cg.moved_vars.contains(r)) {
                let msg = OwnedBytes.init(cg.alloc);
                msg.appendFmt("Use of moved variable '{s}'", .{r})?;
                cg.reportErrorAt(arrow.span, msg.asSlice())?;
            }
            let lty_copy = OwnedBytes.fromSlice(cg.alloc, lty)?;
            cap_names.push(cg.internStr(r)?)?;
            cap_tys.push(cg.internStr(lty_copy.asSlice())?)?;
        }
    }

    // Save current codegen emission state for lambda body
    const saved_fn = cg.current_zig_fn_name;
    const saved_ret = cg.current_fn_ret_ty;
    const saved_sm = cg.is_state_machine;
    const saved_async = cg.current_fn_is_async;
    const saved_indent = cg.indent_level;
    const saved_pc = cg.pc_counter;
    const saved_cases_len = cg.cases.len;
    let saved_case_buf = OwnedBytes.fromSlice(cg.alloc, cg.current_case_content.asSlice())?;
    const saved_case_nl = cg.current_case_content.newline_count;
    cg.current_case_content.clear();

    cg.pushScope()?;
    cg.current_zig_fn_name = cg.internStr(fn_name)?;
    cg.current_fn_ret_ty = arrow.return_type;
    cg.pc_counter = 0;

    let ci: usize = 0;
    while (ci < cap_names.len) : (ci += 1) {
        let cn_buf = OwnedBytes.fromSlice(cg.alloc, cg.strSlice(cap_names.items[ci]))?;
        const ct = cg.strSlice(cap_tys.items[ci]);
        let safe_ty = OwnedBytes.init(cg.alloc);
        if (std.mem.eql(u8, ct, "anytype")) {
            safe_ty.appendSlice("Message")?;
        } else if (ct.len > 0 && ct[0] == '!') {
            safe_ty.appendFmt("anyerror!{s}", .{ct[1..]})?;
        } else {
            safe_ty.appendSlice(ct)?;
        }
        cg.setLocalZigType(cn_buf.asSlice(), safe_ty.asSlice())?;
        fn_out.appendSlice("    ")?;
        appendEscapedZigIdent(&fn_out, cn_buf.asSlice())?;
        fn_out.appendFmt(": {s},\n", .{safe_ty.asSlice()})?;
    }

    let p2: usize = 0;
    while (p2 < arrow.params.len) : (p2 += 1) {
        const pid_node = cg.pool.getIdSlice(arrow.params)[p2];
        switch (cg.pool.getPattern(pid_node)) {
            .Ident => |pid| {
                const ps = cg.astIdentText(pid);
                cg.setLocalZigType(ps, "?*anyopaque")?;
                fn_out.appendSlice("    ")?;
                appendEscapedZigIdent(&fn_out, ps)?;
                fn_out.appendSlice(": ?*anyopaque = null,\n")?;
            },
            else => {},
        }
    }

    const is_sync_block = !cg.is_beam_mode
        && cap_names.len == 0
        && arrow.params.len == 0
        && switch (arrow.body) {
            .Block => |b| !blockNeedsStateMachine(cg, b),
            else => false,
        };

    if (is_sync_block) {
        fn_out.appendFmt(
            "}};\npub fn {s}(__cp_raw_ptr: *anyopaque) anyerror!void {{\n    const __cp_lambda_ctx: *{s} = @ptrCast(@alignCast(__cp_raw_ptr));\n    _ = &__cp_lambda_ctx;\n",
            .{ fn_name, ctx_name },
        )?;
        cg.is_state_machine = false;
        cg.current_fn_is_async = false;
        cg.indent_level = 1;
        switch (arrow.body) {
            .Block => |b| {
                let si: usize = 0;
                while (si < b.body.len) : (si += 1) {
                    const st_id = cg.pool.getIdSlice(b.body)[si];
                    emitStmt(cg, st_id)?;
                }
                fn_out.appendSlice(cg.current_case_content.asSlice())?;
                const b_len = b.body.len;
                const ends_ret = b_len > 0 && switch (cg.pool.getStmt(cg.pool.getIdSlice(b.body)[b_len - 1])) { .Return => true, else => false };
                if (!ends_ret) {
                    fn_out.appendSlice(
                        "    if (__cp_lambda_ctx._parent) |__cp_parent| { schedule(__cp_lambda_ctx._parent_fn.?, __cp_parent); }\n    return;\n",
                    )?;
                }
            },
            else => {},
        }
        fn_out.appendSlice("}\n\n")?;
    } else {
        cg.is_state_machine = true;
        cg.current_fn_is_async = true;
        switch (arrow.body) {
            .Block => |b| extractLocalVarsToBuf(cg, b, &fn_out)?,
            else => {},
        }
        fn_out.appendFmt(
            "}};\npub fn {s}(__cp_raw_ptr: *anyopaque) anyerror!void {{\n    const ctx: *{s} = @ptrCast(@alignCast(__cp_raw_ptr)); while (true) {{ switch (ctx.pc) {{\n",
            .{ fn_name, ctx_name },
        )?;
        cg.indent_level = 2;
        switch (arrow.body) {
            .Expr => |e| {
                const is_assign = e != NO_NODE && switch (cg.pool.getExpr(e)) {
                    .Bin => |b| b.op == BinaryOp.Assign,
                    else => false,
                };
                let ec = emitExprToOwned(cg, e)?;
                let line = OwnedBytes.init(cg.alloc);
                if (is_assign) {
                    line.appendFmt(
                        "{s}; const __ret_val = {{}}; if (ctx._parent) |__cp_parent| {{ const base: *BaseContext = @ptrCast(@alignCast(__cp_parent)); base.await_result = cp_message_from(__ret_val); schedule(ctx._parent_fn.?, __cp_parent); }} return;",
                        .{ec.asSlice()},
                    )?;
                } else {
                    line.appendFmt(
                        "const __ret_val = {s}; if (ctx._parent) |__cp_parent| {{ const base: *BaseContext = @ptrCast(@alignCast(__cp_parent)); base.await_result = cp_message_from(__ret_val); schedule(ctx._parent_fn.?, __cp_parent); }} return;",
                        .{ec.asSlice()},
                    )?;
                }
                cg.writeToCase(line.asSlice())?;
            },
            .Block => |b| {
                let si: usize = 0;
                while (si < b.body.len) : (si += 1) {
                    const st_id = cg.pool.getIdSlice(b.body)[si];
                    emitStmt(cg, st_id)?;
                }
            },
        }
        emitCurrentCase(cg)?;
        let ki = saved_cases_len;
        while (ki < cg.cases.len) : (ki += 1) {
            fn_out.appendSlice(cg.strSlice(cg.cases.items[ki]))?;
        }
        cg.cases.len = saved_cases_len;
        fn_out.appendSlice("        else => unreachable,\n    } } }\n\n")?;
    }

    cg.current_case_content.clear();
    cg.current_case_content.pushStr(saved_case_buf.asSlice())?;
    cg.current_case_content.newline_count = saved_case_nl;
    cg.popScope();
    cg.current_zig_fn_name = saved_fn;
    cg.current_fn_ret_ty = saved_ret;
    cg.is_state_machine = saved_sm;
    cg.current_fn_is_async = saved_async;
    cg.indent_level = saved_indent;
    cg.pc_counter = saved_pc;

    cg.lambda_funcs.push(cg.internStr(fn_out.asSlice())?)?;
    out.appendSlice(fn_name)?;
}
