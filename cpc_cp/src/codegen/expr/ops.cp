// cpc_cp/src/codegen/expr/ops.cp
// 1:1 lossless port of `cpc/src/codegen/expr/ops.rs` + `generate_pipeline` from `pattern.rs`.
// Emits identifiers, borrows, moves, binary/compound/assignment/pipeline ops,
// `as` casts (`cp_cast_int`/`cp_cast_float` + `@typeInfo(Dest)` runtime dispatch),
// unary bitwise/negation/deref/unwrap, string/slice equality, and vector arithmetic.

import std from "std";
import { OwnedBytes, ManagedVec, RaiiColError } from "cap:col";
import { Span, NO_NODE } from "../../span.cp";
import {
    TypeId, TypeNode, ExprId, Expr, Lit, BinaryOp,
} from "../../ast.cp";
import {
    appendEscapedZigIdent, isAllCapsConstIdent, isZigPrimitiveIdent,
} from "../zig_escape.cp";
import { ReceiverMode } from "../prelude.cp";
import { Codegen, CgStr } from "../state.cp";
import {
    splitBeforeGenericOrCall, resolveTypeAliasDeep, resolveTypeAliasSym,
    isExplicitPtrType, isNumericType, isVectorType, unwrapOptional,
    extractNotNullVars, isClassField, mapTypeToOwned,
} from "../types_map.cp";
import { inferCpType, isVectorExpr } from "../types_infer.cp";
import { inferZigExprType } from "../types_infer_zig.cp";
import { checkBorrowOnExpr } from "../borrow.cp";
import {
    isUntypedNumericLit, numericTargetZigTypeForIfLit,
    tryEmitRuntimeIfWithNumericType,
} from "./control.cp";
import {
    emitExprWithExpectedFixedArray, emitExprWithExpectedTuple,
} from "./call_spawn.cp";
import { buildRetStmtForFallback } from "./error_flow.cp";
import {
    emitExprToOwned, emitLvalueExpr, escapeZigStringCompat,
} from "./mod.cp";

fn isAsciiUpper(b: u8): bool {
    return b >= 'A' && b <= 'Z';
}

fn isAsciiDigit(b: u8): bool {
    return b >= '0' && b <= '9';
}

pub fn isSelfPtrReceiver(cg: *Codegen): bool {
    if (ty := cg.getLocalZigType("self")) {
        const t = std.mem.trim(u8, ty, " \t\r\n");
        return t.len > 0 && t[0] == '*' && !std.mem.startsWith(u8, t, "[*");
    }
    return false;
}

pub fn isSelfReceiverIdent(cg: *Codegen, expr_id: ExprId): bool {
    if (expr_id == NO_NODE) return false;
    switch (cg.pool.getExpr(expr_id)) {
        .Ident => |id| {
            const sym = cg.astIdentText(id);
            return std.mem.eql(u8, sym, "_")
                || std.mem.eql(u8, sym, "this")
                || std.mem.eql(u8, sym, "self");
        },
        else => return false,
    }
}

pub fn isZigHeapPtrType(cg: *Codegen, ty_id: TypeId): bool {
    if (ty_id == NO_NODE) return false;
    switch (cg.pool.getType(ty_id)) {
        .Map, .Dict, .Set, .BorrowType, .RawPtr => return true,
        .Ref => |cid| {
            const sym = cg.astIdentText(cid);
            const resolved_sym = resolveTypeAliasSym(cg, sym);
            const base_name = splitBeforeGenericOrCall(resolved_sym);
            if (cg.ref_classes.contains(sym)
                || cg.ref_classes.contains(resolved_sym)
                || cg.ref_classes.contains(base_name)
                || cg.value_classes.contains(sym)
                || cg.value_classes.contains(resolved_sym)
                || cg.value_classes.contains(base_name)
                || cg.enum_defs.contains(sym)
                || cg.enum_defs.contains(resolved_sym)
                || cg.enum_defs.contains(base_name))
            {
                return false;
            }
            if (!cg.class_defs.contains(base_name)
                && (std.mem.eql(u8, base_name, "Map")
                    || std.mem.eql(u8, base_name, "Dict")
                    || std.mem.eql(u8, base_name, "Set")
                    || std.mem.eql(u8, base_name, "RegExp")
                    || std.mem.eql(u8, base_name, "Task")
                    || std.mem.eql(u8, base_name, "Server")
                    || std.mem.eql(u8, base_name, "Socket")
                    || std.mem.eql(u8, base_name, "Request")
                    || std.mem.eql(u8, base_name, "Response")
                    || std.mem.eql(u8, base_name, "VecDeque")
                    || std.mem.eql(u8, base_name, "BinaryHeap")
                    || std.mem.eql(u8, base_name, "BTreeMap")
                    || std.mem.eql(u8, base_name, "BTreeSet")))
            {
                return true;
            }
            return cg.class_defs.contains(base_name);
        },
        else => return false,
    }
}

pub fn isImplicitZigHeapPtrType(cg: *Codegen, ty_id: TypeId): bool {
    if (isExplicitPtrType(cg, ty_id)) return false;
    return isZigHeapPtrType(cg, ty_id);
}

fn unwrapAligned(cg: *Codegen, ty_id: TypeId): TypeId {
    let cur = ty_id;
    let depth: usize = 0;
    while (cur != NO_NODE && depth < 16) : (depth += 1) {
        switch (cg.pool.getType(cur)) {
            .Aligned => |al| { cur = al.inner; },
            else => break,
        }
    }
    return cur;
}

fn isIntCastTy(cg: *Codegen, ty_id: TypeId): bool {
    if (ty_id == NO_NODE) return false;
    switch (cg.pool.getType(ty_id)) {
        .U8, .I8, .U16, .I16, .I32, .U32, .I64, .U64, .U128, .I128, .ISize, .USize => return true,
        .Ref => |id| {
            const sym = cg.astIdentText(id);
            if (std.mem.eql(u8, sym, "c_int") || std.mem.eql(u8, sym, "c_uint")
                || std.mem.eql(u8, sym, "c_short") || std.mem.eql(u8, sym, "c_ushort")
                || std.mem.eql(u8, sym, "c_long") || std.mem.eql(u8, sym, "c_ulong")
                || std.mem.eql(u8, sym, "c_char") || std.mem.eql(u8, sym, "c_uchar")) return true;
            if (sym.len > 1 && (sym[0] == 'u' || sym[0] == 'i')) {
                let i: usize = 1;
                while (i < sym.len) : (i += 1) { if (!isAsciiDigit(sym[i])) return false; }
                return true;
            }
            return false;
        },
        else => return false,
    }
}

fn isFloatCastTy(cg: *Codegen, ty_id: TypeId): bool {
    if (ty_id == NO_NODE) return false;
    switch (cg.pool.getType(ty_id)) {
        .F32, .F64 => return true,
        .Ref => |id| {
            const sym = cg.astIdentText(id);
            return std.mem.eql(u8, sym, "f16")
                || std.mem.eql(u8, sym, "f32")
                || std.mem.eql(u8, sym, "f64")
                || std.mem.eql(u8, sym, "f80")
                || std.mem.eql(u8, sym, "f128");
        },
        else => return false,
    }
}

fn isZigFixedArrayStr(ty: []const u8): bool {
    const t = std.mem.trim(u8, ty, " \t\r\n");
    return t.len > 0
        && t[0] == '['
        && !std.mem.startsWith(u8, t, "[*")
        && !std.mem.startsWith(u8, t, "[]")
        && !std.mem.startsWith(u8, t, "[:");
}

fn isZigSliceStr(ty: []const u8): bool {
    const t = std.mem.trim(u8, ty, " \t\r\n");
    return std.mem.startsWith(u8, t, "[]") || std.mem.startsWith(u8, t, "[:");
}

fn isNullExprNode(cg: *Codegen, eid: ExprId): bool {
    if (eid == NO_NODE) return false;
    switch (cg.pool.getExpr(eid)) {
        .Lit => |l| return switch (l) {
            .Null => true,
            else => false,
        },
        .Ident => |id| return std.mem.eql(u8, cg.astIdentText(id), "null"),
        else => return false,
    }
}

fn isNumLitExpr(cg: *Codegen, eid: ExprId): bool {
    if (eid == NO_NODE) return false;
    switch (cg.pool.getExpr(eid)) {
        .Lit => |l| return switch (l) {
            .Int, .Float => true,
            else => false,
        },
        else => return false,
    }
}

fn isPrimitiveScalarExpr(cg: *Codegen, eid: ExprId, ty_id: TypeId): bool {
    if (ty_id != NO_NODE) {
        if (isNumericType(cg, ty_id)) return true;
        switch (cg.pool.getType(ty_id)) {
            .Bool => return true,
            else => {},
        }
    }
    if (eid == NO_NODE) return false;
    switch (cg.pool.getExpr(eid)) {
        .Lit => |l| return switch (l) {
            .Int, .Float, .Bool => true,
            else => false,
        },
        .Member => |mid| {
            const p = cg.astIdentText(cg.pool.getMemberExpr(mid).prop);
            return std.mem.eql(u8, p, "len") || std.mem.eql(u8, p, "length");
        },
        else => return false,
    }
}

fn isTypeCmpExpr(cg: *Codegen, eid: ExprId): bool {
    if (eid == NO_NODE) return false;
    switch (cg.pool.getExpr(eid)) {
        .Ident => |id| {
            const sym = cg.astIdentText(id);
            return isZigPrimitiveIdent(sym)
                && !cg.locals.contains(sym)
                && !cg.local_renames.contains(sym);
        },
        .Builtin => |b| {
            const bn = cg.astStrText(b.name);
            return std.mem.eql(u8, bn, "@TypeOf")
                || std.mem.eql(u8, bn, "@typeOf")
                || std.mem.eql(u8, bn, "@FieldType")
                || std.mem.eql(u8, bn, "@fieldType");
        },
        .Call => |c| {
            if (c.callee != NO_NODE) {
                switch (cg.pool.getExpr(c.callee)) {
                    .Ident => |id| {
                        const sym = cg.astIdentText(id);
                        return std.mem.eql(u8, sym, "@TypeOf")
                            || std.mem.eql(u8, sym, "@typeOf")
                            || std.mem.eql(u8, sym, "@FieldType")
                            || std.mem.eql(u8, sym, "@fieldType");
                    },
                    else => {},
                }
            }
            return false;
        },
        else => return false,
    }
}

fn isErrSetExprStr(cg: *Codegen, s: []const u8): bool {
    let t = std.mem.trim(u8, s, " \t\r\n");
    while (t.len > 0 && t[0] == '(') t = t[1..];
    while (t.len > 0 && t[t.len - 1] == ')') t = t[0 .. t.len - 1];
    if (std.mem.startsWith(u8, t, "error{") || std.mem.startsWith(u8, t, "error {")) {
        return true;
    }
    const has_err_merge = std.mem.indexOf(u8, t, " || ") != null;
    if (has_err_merge) {
        return true;
    }
    if (std.mem.indexOfScalar(u8, t, ' ') != null
        || std.mem.indexOf(u8, t, "==") != null
        || std.mem.indexOf(u8, t, "!=") != null
        || std.mem.indexOfScalar(u8, t, '<') != null
        || std.mem.indexOfScalar(u8, t, '>') != null)
    {
        return false;
    }
    if (std.mem.eql(u8, t, "OOM")
        || std.mem.eql(u8, t, "anyerror")
        || std.mem.eql(u8, t, "Error")
        || cg.error_sets.contains(t))
    {
        return true;
    }
    if (dot_idx := std.mem.lastIndexOfScalar(u8, t, '.')) {
        const last = t[dot_idx + 1 ..];
        if (std.mem.eql(u8, last, "OOM")
            || std.mem.eql(u8, last, "Error")
            || (last.len > 0 && isAsciiUpper(last[0]) && std.mem.endsWith(u8, last, "Error"))
            || cg.error_sets.contains(last))
        {
            return true;
        }
    }
    return false;
}

pub fn emitPipeline(
    cg: *Codegen,
    left: ExprId,
    right: ExprId,
    out: *OwnedBytes,
): RaiiColError!void {
    const pipe_id = cg.nextLambda();
    let pipe_var_buf = OwnedBytes.init(cg.alloc);
    pipe_var_buf.appendFmt("__pipe_{d}", .{pipe_id})?;
    const pipe_var = pipe_var_buf.asSlice();

    let l_code = emitExprToOwned(cg, left)?;
    const left_ty = inferCpType(cg, left)?;
    if (left_ty != NO_NODE) {
        cg.var_types.put(pipe_var, left_ty)?;
    }
    const pipe_ref = cg.pool.internStr(pipe_var)?;
    const transformed_rhs = cg.pool.transformPipelineRhs(right, pipe_ref)?;
    let r_code = emitExprToOwned(cg, transformed_rhs)?;
    if (left_ty != NO_NODE) {
        * = cg.var_types.remove(pipe_var);
    }
    out.appendFmt(
        "(blk_p_{d}: {{ const {s} = {s}; break :blk_p_{d} {s}; }})",
        .{ pipe_id, pipe_var, l_code.asSlice(), pipe_id, r_code.asSlice() },
    )?;
}

fn emitIdentExpr(cg: *Codegen, i: anytype, out: *OwnedBytes): RaiiColError!void {
    const sym = cg.astIdentText(i);
    if (cg.moved_vars.contains(sym)
        || ((std.mem.eql(u8, sym, "this") || std.mem.eql(u8, sym, "_"))
            && (cg.moved_vars.contains("this") || cg.moved_vars.contains("_"))))
    {
        let msg = OwnedBytes.init(cg.alloc);
        msg.appendFmt("Use of moved value '{s}'", .{sym})?;
        cg.reportErrorAt(i.span, msg.asSlice())?;
    }
    if (!cg.is_lib_mode && cg.uninitialized_vars.contains(sym)) {
        let msg = OwnedBytes.init(cg.alloc);
        msg.appendFmt("Variable '{s}' read before initialization", .{sym})?;
        cg.reportErrorAt(i.span, msg.asSlice())?;
    }
    if (std.mem.eql(u8, sym, "@is_beam") || std.mem.eql(u8, sym, "@is_nest")) {
        out.appendSlice(if (cg.is_beam_mode) "true" else "false")?;
        return;
    }
    if (std.mem.eql(u8, sym, "@build_profile")) {
        out.appendSlice("@as([]const u8, \"")?;
        escapeZigStringCompat(cg.strSlice(cg.build_profile), out)?;
        out.appendSlice("\")")?;
        return;
    }
    if (std.mem.eql(u8, sym, "@workers")) {
        out.appendSlice("@as([]const u8, \"")?;
        escapeZigStringCompat(cg.strSlice(cg.resolved_workers_spec), out)?;
        out.appendSlice("\")")?;
        return;
    }
    if (std.mem.eql(u8, sym, "@self")) {
        if (cg.is_state_machine) {
            out.appendSlice("ctx._self")?;
        } else {
            let rt_nid = cg.rtSym("current_node_id")?;
            out.appendFmt("PID{{ .node_id = {s}, .local_id = 1 }}", .{rt_nid.asSlice()})?;
        }
        return;
    }
    if (std.mem.eql(u8, sym, "@sender")) {
        out.appendSlice(if (cg.is_state_machine) "ctx.received_sender.?" else "PID{ .node_id = 0, .local_id = 0 }")?;
        return;
    }
    if (cg.in_type_expr_ctx && isZigPrimitiveIdent(sym)) { out.appendSlice(sym)?; return; }
    if (renamed := cg.param_shadow_renames.get(sym)) { out.appendSlice(cg.strSlice(renamed))?; return; }
    if (std.mem.eql(u8, sym, "c") && cg.c_includes.len > 0 && !cg.locals.contains("c")) {
        out.appendSlice("__c_stdlib")?;
    } else if (std.mem.eql(u8, sym, "this") && cg.locals.contains("this") && !cg.locals.contains("self")) {
        out.appendSlice("this")?;
    } else if (std.mem.eql(u8, sym, "this") || std.mem.eql(u8, sym, "_")) {
        out.appendSlice(if (cg.is_state_machine) "ctx.self" else "self")?;
    } else if (std.mem.eql(u8, sym, "Infinity") && !cg.locals.contains(sym)) {
        out.appendSlice("std.math.inf(f64)")?;
    } else if (std.mem.eql(u8, sym, "NaN") && !cg.locals.contains(sym)) {
        out.appendSlice("std.math.nan(f64)")?;
    } else if (std.mem.eql(u8, sym, "undefined") && !cg.locals.contains(sym)) {
        out.appendSlice("null")?;
    } else if (cg.globals.contains(sym)) {
        appendEscapedZigIdent(out, sym)?;
    } else if (std.mem.eql(u8, sym, "true") || std.mem.eql(u8, sym, "false") || std.mem.eql(u8, sym, "null")
        || (sym.len > 0 && (sym[0] == '@' || sym[0] == '['))
        || std.mem.startsWith(u8, sym, "__pipe_") || std.mem.endsWith(u8, sym, "_Context"))
    {
        out.appendSlice(sym)?;
    } else if (cg.is_comptime) {
        if (rn := cg.local_renames.get(sym)) out.appendSlice(cg.strSlice(rn))? else out.appendSlice(sym)?;
    } else if (cg.locals.contains(sym)) {
        let base = OwnedBytes.init(cg.alloc);
        if (cg.is_state_machine && !cg.inline_closure_params.contains(sym) && !cg.block_locals.contains(sym)) {
            base.appendSlice("ctx.")?;
            appendEscapedZigIdent(&base, sym)?;
        } else {
            let rz = cg.resolveLocalZigName(sym)?;
            base.appendSlice(rz.asSlice())?;
        }
        if (cg.mut_borrow_loop_vars.contains(sym)) {
            out.appendFmt("({s}.*)", .{base.asSlice()})?;
        } else if (cg.narrowed_null_vars.contains(sym)) {
            out.appendFmt("({s}.?)", .{base.asSlice()})?;
        } else {
            out.appendSlice(base.asSlice())?;
        }
    } else if (cg.mut_borrow_loop_vars.contains(sym)) {
        let rz = cg.resolveLocalZigName(sym)?;
        out.appendFmt("({s}.*)", .{rz.asSlice()})?;
    } else if (cg.is_class_method && isClassField(cg, sym)) {
        if (cg.moved_vars.contains("this") || cg.moved_vars.contains("_")) {
            let msg = OwnedBytes.init(cg.alloc);
            msg.appendFmt("Use of moved value '_' when accessing field '{s}'", .{sym})?;
            cg.reportErrorAt(i.span, msg.asSlice())?;
        }
        let base = OwnedBytes.init(cg.alloc);
        base.appendSlice(if (cg.is_state_machine) "ctx.self." else "self.")?;
        base.appendSlice(sym)?;
        if (cg.narrowed_null_vars.contains(sym)) out.appendFmt("({s}.?)", .{base.asSlice()})? else out.appendSlice(base.asSlice())?;
    } else if (cg.local_trampolines.contains(sym)) {
        out.appendFmt("__cp_trampoline_{s}.{s}", .{ sym, sym })?;
    } else if (cg.narrowed_null_vars.contains(sym)) {
        let rz = cg.resolveLocalZigName(sym)?;
        out.appendFmt("({s}.?)", .{rz.asSlice()})?;
    } else if (rn := cg.local_renames.get(sym)) {
        out.appendSlice(cg.strSlice(rn))?;
    } else {
        out.appendSlice(sym)?;
    }
}

/// Emits operator, identifier, borrow, move, cast, and unary expressions.
pub fn emitExprOps(
    cg: *Codegen,
    expr_id: ExprId,
    out: *OwnedBytes,
): RaiiColError!void {
    if (expr_id == NO_NODE) {
        out.appendByte('0')?;
        return;
    }
    switch (cg.pool.getExpr(expr_id)) {
        .Ident => |i| emitIdentExpr(cg, i, out)?,
        .Borrow => |b| {
            emitBorrowExpr(cg, expr_id, b.expr, b.is_mut, out)?;
        },
        .Move => |inner| {
            emitMoveExpr(cg, expr_id, inner, out)?;
        },
        .Bin => |bin| {
            if (bin.op == BinaryOp.Pipe) {
                emitPipeline(cg, bin.left, bin.right, out)?;
                return;
            }
            emitBinaryExpr(cg, bin.op, bin.left, bin.right, out)?;
        },
        .Cast => |c| {
            emitCastExpr(cg, expr_id, c.expr, c.target_ty, out)?;
        },
        .BitNot => |inner| {
            let ic = emitExprToOwned(cg, inner)?;
            out.appendFmt("(~{s})", .{ic.asSlice()})?;
        },
        .Neg => |inner| {
            let ic = emitExprToOwned(cg, inner)?;
            const s = ic.asSlice();
            if (s.len > 0 && s[0] == '-') {
                out.appendFmt("(-({s}))", .{s})?;
            } else {
                out.appendFmt("(-{s})", .{s})?;
            }
        },
        .Deref => |inner| {
            let ic = emitExprToOwned(cg, inner)?;
            let is_simple = false;
            if (inner != NO_NODE) {
                switch (cg.pool.getExpr(inner)) {
                    .Ident, .Member, .Deref => { is_simple = true; },
                    else => {},
                }
            }
            if (is_simple) {
                out.appendFmt("{s}.*", .{ic.asSlice()})?;
            } else {
                out.appendFmt("({s}).*", .{ic.asSlice()})?;
            }
        },
        .Unwrap => |inner| {
            let was_narrowed = false;
            let narrow_sym: []const u8 = "";
            if (inner != NO_NODE) {
                switch (cg.pool.getExpr(inner)) {
                    .Ident => |id| {
                        const sym = cg.astIdentText(id);
                        if (cg.narrowed_null_vars.contains(sym)) {
                            * = cg.narrowed_null_vars.remove(sym);
                            was_narrowed = true;
                            narrow_sym = sym;
                        }
                    },
                    else => {},
                }
            }
            let ic = emitExprToOwned(cg, inner)?;
            if (was_narrowed) {
                cg.narrowed_null_vars.put(narrow_sym, 1)?;
            }
            let is_simple = false;
            if (inner != NO_NODE) {
                switch (cg.pool.getExpr(inner)) {
                    .Ident, .Member, .Deref => { is_simple = true; },
                    else => {},
                }
            }
            if (is_simple) {
                out.appendFmt("{s}.?", .{ic.asSlice()})?;
            } else {
                out.appendFmt("({s}).?", .{ic.asSlice()})?;
            }
        },
        else => {
            out.appendByte('0')?;
        },
    }
}

fn isBorrowIdentType(cg: *Codegen, sym: []const u8): bool {
    const is_local_or_param = cg.locals.contains(sym)
        || cg.var_types.contains(sym)
        || (cg.current_fn_params.contains(sym) && !cg.type_param_names.contains(sym));
    const is_explicit_type = cg.type_param_names.contains(sym)
        || cg.class_defs.contains(sym)
        || cg.enum_defs.contains(sym)
        || cg.trait_defs.contains(sym)
        || cg.type_aliases.contains(sym)
        || cg.type_namespace_vars.contains(sym);
    const is_known_type = is_explicit_type
        || (cg.value_classes.contains(sym)
            && !isAllCapsConstIdent(sym)
            && sym.len > 0 && isAsciiUpper(sym[0]));
    const is_val = is_local_or_param || (cg.globals.contains(sym) && !is_known_type);
    if (is_val) return false;
    if (is_known_type) return true;
    return (cg.in_type_expr_ctx || cg.in_container_const)
        && (isZigPrimitiveIdent(sym)
            || std.mem.eql(u8, sym, "string")
            || (sym.len > 0 && isAsciiUpper(sym[0]) && !isAllCapsConstIdent(sym)));
}

fn emitBorrowExpr(
    cg: *Codegen,
    expr_id: ExprId,
    inner: ExprId,
    is_mut: bool,
    out: *OwnedBytes,
): RaiiColError!void {
    if (!is_mut && inner != NO_NODE) {
        switch (cg.pool.getExpr(inner)) {
            .Array => |elems| {
                if (elems.len == 0) {
                    out.appendSlice("&.{}")?;
                    return;
                }
            },
            else => {},
        }
    }
    if (inner != NO_NODE) {
        switch (cg.pool.getExpr(inner)) {
            .Ident => |i| {
                const sym = cg.astIdentText(i);
                if (cg.type_param_names.contains(sym) || isBorrowIdentType(cg, sym)) {
                    out.appendSlice(if (is_mut) "*" else "*const ")?;
                    out.appendSlice(sym)?;
                    return;
                }
                if (cg.local_trampolines.contains(sym)) {
                    out.appendFmt("&__cp_trampoline_{s}.{s}", .{ sym, sym })?;
                    return;
                }
                * = cg.uninitialized_vars.remove(sym);
                if (std.mem.eql(u8, sym, "this") || std.mem.eql(u8, sym, "_") || isClassField(cg, sym)) {
                    if (is_mut && cg.current_receiver_mode == ReceiverMode.ReadOnly) {
                        let msg = OwnedBytes.init(cg.alloc);
                        msg.appendFmt(
                            "Cannot take mutable borrow '*' of '{s}' in a read-only method (add '*_' as first parameter)",
                            .{sym},
                        )?;
                        cg.reportErrorAt(i.span, msg.asSlice())?;
                    }
                } else if (is_mut
                    && cg.current_fn_params.contains(sym)
                    && !cg.mutable_fn_params.contains(sym))
                {
                    let msg = OwnedBytes.init(cg.alloc);
                    msg.appendFmt(
                        "Cannot take mutable borrow '*{s}' from read-only parameter (declare as '{s}: *T')",
                        .{ sym, sym },
                    )?;
                    cg.reportErrorAt(i.span, msg.asSlice())?;
                }
            },
            else => {},
        }
    }

    checkBorrowOnExpr(cg, expr_id)?;
    let inner_code = emitLvalueExpr(cg, inner)?;

    let is_type_name = false;
    if (inner != NO_NODE) {
        switch (cg.pool.getExpr(inner)) {
            .Ident => |id| {
                is_type_name = isBorrowIdentType(cg, cg.astIdentText(id));
            },
            .Member => |mid| {
                const prop = cg.astIdentText(cg.pool.getMemberExpr(mid).prop);
                is_type_name = (cg.in_type_expr_ctx || cg.in_container_const || is_mut)
                    && prop.len > 0 && isAsciiUpper(prop[0])
                    && !isAllCapsConstIdent(prop);
            },
            .Borrow, .Call => {
                is_type_name = cg.in_type_expr_ctx || cg.in_container_const;
            },
            .TypeVal => {
                is_type_name = true;
            },
            else => {},
        }
    }
    if (is_type_name) {
        out.appendSlice(if (is_mut) "*" else "*const ")?;
        out.appendSlice(inner_code.asSlice())?;
        return;
    }

    let already_ptr = false;
    const inferred = inferCpType(cg, inner)?;
    if (inferred != NO_NODE) {
        already_ptr = isImplicitZigHeapPtrType(cg, inferred);
    } else if (inner != NO_NODE) {
        switch (cg.pool.getExpr(inner)) {
            .Member, .Index => {
                already_ptr = false;
            },
            .Ident => |id| {
                const sym = cg.astIdentText(id);
                const vty = cg.var_types.get(sym) orelse NO_NODE;
                if (vty != NO_NODE) {
                    const clean_ty = if (cg.narrowed_null_vars.contains(sym)) unwrapOptional(cg, vty) else vty;
                    already_ptr = isImplicitZigHeapPtrType(cg, clean_ty);
                } else if (zig_ty := cg.getLocalZigType(sym)) {
                    let clean_z = zig_ty;
                    if (cg.narrowed_null_vars.contains(sym)) {
                        while (clean_z.len > 0 && clean_z[0] == '?') clean_z = clean_z[1..];
                    }
                    let pointee_opt: ([]const u8)? = null;
                    if (std.mem.startsWith(u8, clean_z, "*const ")) {
                        pointee_opt = clean_z[7..];
                    } else if (clean_z.len > 0 && clean_z[0] == '*') {
                        pointee_opt = clean_z[1..];
                    }
                    if (pointee := pointee_opt) {
                        if ((pointee.len == 0 || pointee[0] != '*') && !std.mem.eql(u8, pointee, "anyopaque")) {
                            const pid = cg.pool.makeIdent(Span.empty(), pointee)?;
                            const pty = cg.pool.pushType(TypeNode{ Ref: pid })?;
                            already_ptr = isImplicitZigHeapPtrType(cg, pty);
                        }
                    }
                }
            },
            else => {},
        }
    }

    if (already_ptr) {
        out.appendSlice(inner_code.asSlice())?;
    } else {
        out.appendFmt("(&{s})", .{inner_code.asSlice()})?;
    }
}

fn emitMoveExpr(
    cg: *Codegen,
    expr_id: ExprId,
    inner: ExprId,
    out: *OwnedBytes,
): RaiiColError!void {
    checkBorrowOnExpr(cg, expr_id)?;
    if (inner != NO_NODE) {
        switch (cg.pool.getExpr(inner)) {
            .Ident => |i| {
                const sym = cg.astIdentText(i);
                if (std.mem.eql(u8, sym, "this") || std.mem.eql(u8, sym, "_")) {
                    if (cg.current_receiver_mode != ReceiverMode.Move) {
                        let msg = OwnedBytes.init(cg.alloc);
                        msg.appendFmt(
                            "Cannot move '{s}' in a non-move method (add 'move _' as first parameter)",
                            .{sym},
                        )?;
                        cg.reportErrorAt(i.span, msg.asSlice())?;
                    }
                    let gen = emitExprToOwned(cg, inner)?;
                    cg.markMoved("this")?;
                    cg.markMoved("_")?;
                    if (!cg.is_state_machine) {
                        out.appendFmt("(blk: {{ __self_moved = true; break :blk {s}; }})", .{gen.asSlice()})?;
                    } else {
                        out.appendSlice(gen.asSlice())?;
                    }
                    return;
                }
                if (cg.current_fn_params.contains(sym) && !cg.move_fn_params.contains(sym)) {
                    let msg = OwnedBytes.init(cg.alloc);
                    msg.appendFmt(
                        "Cannot move borrowed reference or read-only parameter '{s}'",
                        .{sym},
                    )?;
                    cg.reportErrorAt(i.span, msg.asSlice())?;
                }
                let gen = emitExprToOwned(cg, inner)?;
                cg.markMoved(sym)?;
                if (!cg.is_state_machine) {
                    if (owner := cg.resolveDropFlagVar(sym)) {
                        out.appendFmt("(blk: {{ __{s}_moved = true; break :blk {s}; }})", .{ owner, gen.asSlice() })?;
                        return;
                    }
                }
                out.appendSlice(gen.asSlice())?;
                return;
            },
            else => {},
        }
    }
    let gen = emitExprToOwned(cg, inner)?;
    out.appendSlice(gen.asSlice())?;
}

fn emitLogicalChain(cg: *Codegen, op: BinaryOp, left: ExprId, right: ExprId, out: *OwnedBytes): RaiiColError!bool {
    if ((op != BinaryOp.LogicalOr && op != BinaryOp.LogicalAnd && op != BinaryOp.Concat) || left == NO_NODE) return false;
    switch (cg.pool.getExpr(left)) { .Bin => |lb| { if (lb.op != op) return false; }, else => return false }
    if (op == BinaryOp.LogicalOr && right != NO_NODE) {
        switch (cg.pool.getExpr(right)) { .Continue, .Break, .Return => return false, else => {} }
    }
    let rhs_stack = ManagedVec<ExprId>.init(cg.alloc);
    rhs_stack.push(right)?;
    let cur = left;
    while (cur != NO_NODE) {
        switch (cg.pool.getExpr(cur)) {
            .Bin => |lb| {
                if (lb.op != op) break;
                if (op == BinaryOp.LogicalOr && lb.right != NO_NODE) {
                    switch (cg.pool.getExpr(lb.right)) { .Continue, .Break, .Return => break, else => {} }
                }
                rhs_stack.push(lb.right)?;
                cur = lb.left;
            },
            else => break,
        }
    }
    let acc = emitExprToOwned(cg, cur)?;
    let k = rhs_stack.len;
    while (k > 0) {
        k -= 1;
        let rc = emitExprToOwned(cg, rhs_stack.items[k])?;
        let next_acc = OwnedBytes.init(cg.alloc);
        const op_str: []const u8 = if (op == BinaryOp.Concat) "++"
            else if (op == BinaryOp.LogicalAnd) "and"
            else if (isErrSetExprStr(cg, acc.asSlice()) || isErrSetExprStr(cg, rc.asSlice())) "||"
            else "or";
        next_acc.appendFmt("({s} {s} {s})", .{ acc.asSlice(), op_str, rc.asSlice() })?;
        acc = next_acc;
    }
    out.appendSlice(acc.asSlice())?;
    return true;
}

fn emitBinaryExpr(
    cg: *Codegen,
    op: BinaryOp,
    left: ExprId,
    right: ExprId,
    out: *OwnedBytes,
): RaiiColError!void {
    if (emitLogicalChain(cg, op, left, right, out)?) return;
    if (op == BinaryOp.Assign && left != NO_NODE) {
        switch (cg.pool.getExpr(left)) {
            .Ident => |id| {
                const sym = cg.astIdentText(id);
                * = cg.uninitialized_vars.remove(sym);
                if (isNullExprNode(cg, right)) {
                    * = cg.narrowed_null_vars.remove(sym);
                }
            },
            .Index => |idx| {
                if (idx.obj != NO_NODE) {
                    switch (cg.pool.getExpr(idx.obj)) {
                        .Ident => |id| {
                            * = cg.uninitialized_vars.remove(cg.astIdentText(id));
                        },
                        else => {},
                    }
                }
            },
            else => {},
        }
    }

    const l_ty = inferCpType(cg, left)?;
    const r_ty = inferCpType(cg, right)?;
    const is_numeric_bin_op = switch (op) {
        .Add, .Sub, .Mul, .Div, .Mod,
        .WrappingAdd, .WrappingSub, .WrappingMul,
        .SaturatingAdd, .SaturatingSub, .SaturatingMul,
        .BitAnd, .BitOr, .BitXor,
        .Eq, .NotEq, .Lt, .Gt, .LtEq, .GtEq => true,
        else => false,
    };
    const is_null_cmp = isNullExprNode(cg, left) || isNullExprNode(cg, right);

    // Emit LHS
    let l_buf = OwnedBytes.init(cg.alloc);
    if (op == BinaryOp.Assign) {
        let was_n = false;
        let n_sym: []const u8 = "";
        if (left != NO_NODE) {
            switch (cg.pool.getExpr(left)) {
                .Ident => |id| {
                    const sym = cg.astIdentText(id);
                    if (cg.narrowed_null_vars.contains(sym)) {
                        * = cg.narrowed_null_vars.remove(sym);
                        was_n = true;
                        n_sym = sym;
                    }
                },
                else => {},
            }
        }
        let lc = emitLvalueExpr(cg, left)?;
        l_buf.appendSlice(lc.asSlice())?;
        if (was_n) cg.narrowed_null_vars.put(n_sym, 1)?;
    } else if (is_null_cmp) {
        let was_n = false;
        let n_sym: []const u8 = "";
        if (left != NO_NODE) {
            switch (cg.pool.getExpr(left)) {
                .Ident => |id| {
                    const sym = cg.astIdentText(id);
                    if (cg.narrowed_null_vars.contains(sym)) {
                        * = cg.narrowed_null_vars.remove(sym);
                        was_n = true;
                        n_sym = sym;
                    }
                },
                else => {},
            }
        }
        let lc = emitExprToOwned(cg, left)?;
        l_buf.appendSlice(lc.asSlice())?;
        if (was_n) cg.narrowed_null_vars.put(n_sym, 1)?;
    } else if (is_numeric_bin_op && isUntypedNumericLit(cg, right) == null && r_ty != NO_NODE) {
        const tgt_opt = numericTargetZigTypeForIfLit(cg, r_ty, left)?;
        if (tgt := tgt_opt) {
            if (!tryEmitRuntimeIfWithNumericType(cg, left, tgt.asSlice(), &l_buf)?) {
                let lc = emitExprToOwned(cg, left)?;
                l_buf.appendSlice(lc.asSlice())?;
            }
        } else {
            let lc = emitExprToOwned(cg, left)?;
            l_buf.appendSlice(lc.asSlice())?;
        }
    } else {
        let lc = emitExprToOwned(cg, left)?;
        l_buf.appendSlice(lc.asSlice())?;
    }

    // Emit RHS
    let r_buf = OwnedBytes.init(cg.alloc);
    if (is_null_cmp) {
        let was_n = false;
        let n_sym: []const u8 = "";
        if (right != NO_NODE) {
            switch (cg.pool.getExpr(right)) {
                .Ident => |id| {
                    const sym = cg.astIdentText(id);
                    if (cg.narrowed_null_vars.contains(sym)) {
                        * = cg.narrowed_null_vars.remove(sym);
                        was_n = true;
                        n_sym = sym;
                    }
                },
                else => {},
            }
        }
        let rc = emitExprToOwned(cg, right)?;
        r_buf.appendSlice(rc.asSlice())?;
        if (was_n) cg.narrowed_null_vars.put(n_sym, 1)?;
    } else if (op == BinaryOp.LogicalAnd) {
        let nn = ManagedVec<CgStr>.init(cg.alloc);
        extractNotNullVars(cg, left, &nn)?;
        cg.pushScope()?;
        let ni: usize = 0;
        while (ni < nn.len) : (ni += 1) {
            cg.markNarrowedNull(cg.strSlice(nn.items[ni]))?;
        }
        let rc = emitExprToOwned(cg, right)?;
        r_buf.appendSlice(rc.asSlice())?;
        cg.popScope();
    } else if (op == BinaryOp.Assign && l_ty != NO_NODE) {
        if (emitExprWithExpectedFixedArray(cg, right, l_ty, &r_buf)?) {
            // handled
        } else if (emitExprWithExpectedTuple(cg, right, l_ty, &r_buf)?) {
            // handled
        } else {
            const tgt_opt = numericTargetZigTypeForIfLit(cg, l_ty, right)?;
            if (tgt := tgt_opt) {
                if (!tryEmitRuntimeIfWithNumericType(cg, right, tgt.asSlice(), &r_buf)?) {
                    let rc = emitExprToOwned(cg, right)?;
                    r_buf.appendSlice(rc.asSlice())?;
                }
            } else {
                let rc = emitExprToOwned(cg, right)?;
                r_buf.appendSlice(rc.asSlice())?;
            }
        }
    } else if (op == BinaryOp.Shl || op == BinaryOp.Shr) {
        let shift_rhs = right;
        while (shift_rhs != NO_NODE) {
            switch (cg.pool.getExpr(shift_rhs)) {
                .Builtin => |b| {
                    const aids = cg.pool.getIdSlice(b.args);
                    if (std.mem.eql(u8, cg.astStrText(b.name), "@intCast") && aids.len == 1) {
                        shift_rhs = aids[0];
                        continue;
                    }
                    break;
                },
                .Call => |c| {
                    const aids = cg.pool.getIdSlice(c.args);
                    if (aids.len == 1 && c.callee != NO_NODE) {
                        switch (cg.pool.getExpr(c.callee)) {
                            .Ident => |id| {
                                if (std.mem.eql(u8, cg.astIdentText(id), "@intCast")) {
                                    shift_rhs = aids[0];
                                    continue;
                                }
                            },
                            else => {},
                        }
                    }
                    break;
                },
                else => break,
            }
        }
        let rc = emitExprToOwned(cg, shift_rhs)?;
        r_buf.appendSlice(rc.asSlice())?;
    } else if (is_numeric_bin_op && isUntypedNumericLit(cg, left) == null && l_ty != NO_NODE) {
        const tgt_opt = numericTargetZigTypeForIfLit(cg, l_ty, right)?;
        if (tgt := tgt_opt) {
            if (!tryEmitRuntimeIfWithNumericType(cg, right, tgt.asSlice(), &r_buf)?) {
                let rc = emitExprToOwned(cg, right)?;
                r_buf.appendSlice(rc.asSlice())?;
            }
        } else {
            let rc = emitExprToOwned(cg, right)?;
            r_buf.appendSlice(rc.asSlice())?;
        }
    } else {
        let rc = emitExprToOwned(cg, right)?;
        r_buf.appendSlice(rc.asSlice())?;
    }

    const l_is_index = left != NO_NODE && switch (cg.pool.getExpr(left)) { .Index => true, else => false };
    const r_is_index = right != NO_NODE && switch (cg.pool.getExpr(right)) { .Index => true, else => false };
    const are_both_numeric = if (l_ty != NO_NODE && r_ty != NO_NODE)
        isNumericType(cg, l_ty) && isNumericType(cg, r_ty)
    else if (l_ty != NO_NODE)
        isNumericType(cg, l_ty) && (isNumLitExpr(cg, right) || r_is_index)
    else if (r_ty != NO_NODE)
        isNumericType(cg, r_ty) && (isNumLitExpr(cg, left) || l_is_index)
    else
        isNumLitExpr(cg, left) || isNumLitExpr(cg, right) || (l_is_index && r_is_index);

    const is_enum_cmp = (left != NO_NODE && switch (cg.pool.getExpr(left)) { .EnumInit => true, else => false })
        || (right != NO_NODE && switch (cg.pool.getExpr(right)) { .EnumInit => true, else => false })
        || (l_ty != NO_NODE && switch (cg.pool.getType(l_ty)) { .Ref => |id| cg.enum_defs.contains(cg.astIdentText(id)), else => false })
        || (r_ty != NO_NODE && switch (cg.pool.getType(r_ty)) { .Ref => |id| cg.enum_defs.contains(cg.astIdentText(id)), else => false });

    const is_bool_cmp = (l_ty != NO_NODE && switch (cg.pool.getType(l_ty)) { .Bool => true, else => false })
        || (r_ty != NO_NODE && switch (cg.pool.getType(r_ty)) { .Bool => true, else => false })
        || (left != NO_NODE && switch (cg.pool.getExpr(left)) { .Lit => |lit| switch (lit) { .Bool => true, else => false }, else => false })
        || (right != NO_NODE && switch (cg.pool.getExpr(right)) { .Lit => |lit| switch (lit) { .Bool => true, else => false }, else => false });

    const is_vec_cmp = (l_ty != NO_NODE && isVectorType(cg, l_ty))
        || (r_ty != NO_NODE && isVectorType(cg, r_ty))
        || isVectorExpr(cg, left)?
        || isVectorExpr(cg, right)?
        || std.mem.indexOf(u8, l_buf.asSlice(), "@Vector(") != null
        || std.mem.indexOf(u8, r_buf.asSlice(), "@Vector(") != null
        || std.mem.startsWith(u8, l_buf.asSlice(), "@splat(")
        || std.mem.startsWith(u8, r_buf.asSlice(), "@splat(");

    if ((op == BinaryOp.Eq || op == BinaryOp.NotEq) && is_enum_cmp && isSelfPtrReceiver(cg)) {
        if (isSelfReceiverIdent(cg, left)) {
            l_buf.appendSlice(".*")?;
        }
        if (isSelfReceiverIdent(cg, right)) {
            r_buf.appendSlice(".*")?;
        }
    }

    const l_is_opt = l_ty != NO_NODE && switch (cg.pool.getType(l_ty)) { .Optional => true, else => false };
    const r_is_opt = r_ty != NO_NODE && switch (cg.pool.getType(r_ty)) { .Optional => true, else => false };
    const l_is_str_expr = left != NO_NODE && switch (cg.pool.getExpr(left)) {
        .Lit => |lit| switch (lit) { .Str => true, else => false },
        .Template => true,
        else => false,
    };
    const r_is_str_expr = right != NO_NODE && switch (cg.pool.getExpr(right)) {
        .Lit => |lit| switch (lit) { .Str => true, else => false },
        .Template => true,
        else => false,
    };
    const l_is_str_ty = l_ty != NO_NODE && switch (cg.pool.getType(l_ty)) { .String => true, else => false };
    const r_is_str_ty = r_ty != NO_NODE && switch (cg.pool.getType(r_ty)) { .String => true, else => false };

    const is_str_cmp = !is_null_cmp && !l_is_opt && !r_is_opt
        && (l_is_str_expr || r_is_str_expr || l_is_str_ty || r_is_str_ty);
    const both_prim_scalar = isPrimitiveScalarExpr(cg, left, l_ty) && isPrimitiveScalarExpr(cg, right, r_ty);
    const is_type_cmp = isTypeCmpExpr(cg, left) || isTypeCmpExpr(cg, right);

    const l = l_buf.asSlice();
    const r = r_buf.asSlice();

    switch (op) {
        .Eq => {
            const has_num = are_both_numeric || isNumLitExpr(cg, left) || isNumLitExpr(cg, right);
            if (is_str_cmp) {
                out.appendFmt("std.mem.eql(u8, {s}, {s})", .{ l, r })?;
            } else if (cg.is_lib_mode || both_prim_scalar || has_num || is_null_cmp || is_enum_cmp || is_bool_cmp || is_vec_cmp || is_type_cmp) {
                out.appendFmt("({s} == {s})", .{ l, r })?;
            } else {
                out.appendFmt("cp_eq({s}, {s})", .{ l, r })?;
            }
        },
        .NotEq => {
            const has_num = are_both_numeric || isNumLitExpr(cg, left) || isNumLitExpr(cg, right);
            if (is_str_cmp) {
                out.appendFmt("!std.mem.eql(u8, {s}, {s})", .{ l, r })?;
            } else if (cg.is_lib_mode || both_prim_scalar || has_num || is_null_cmp || is_enum_cmp || is_bool_cmp || is_vec_cmp || is_type_cmp) {
                out.appendFmt("({s} != {s})", .{ l, r })?;
            } else {
                out.appendFmt("cp_neq({s}, {s})", .{ l, r })?;
            }
        },
        .Add => {
            const is_str_concat = l_is_str_ty || r_is_str_ty || l_is_str_expr || r_is_str_expr;
            if (cg.is_lib_mode || !is_str_concat || are_both_numeric) {
                out.appendFmt("({s} + {s})", .{ l, r })?;
            } else {
                out.appendFmt("cp_add({s}, {s})", .{ l, r })?;
            }
        },
        .Lt => {
            if (cg.is_lib_mode || !(l_is_str_ty && r_is_str_ty) || are_both_numeric) {
                out.appendFmt("({s} < {s})", .{ l, r })?;
            } else {
                out.appendFmt("cp_lt({s}, {s})", .{ l, r })?;
            }
        },
        .Gt => {
            if (cg.is_lib_mode || !(l_is_str_ty && r_is_str_ty) || are_both_numeric) {
                out.appendFmt("({s} > {s})", .{ l, r })?;
            } else {
                out.appendFmt("cp_gt({s}, {s})", .{ l, r })?;
            }
        },
        .LtEq => {
            if (cg.is_lib_mode || !(l_is_str_ty && r_is_str_ty) || are_both_numeric) {
                out.appendFmt("({s} <= {s})", .{ l, r })?;
            } else {
                out.appendFmt("cp_lte({s}, {s})", .{ l, r })?;
            }
        },
        .GtEq => {
            if (cg.is_lib_mode || !(l_is_str_ty && r_is_str_ty) || are_both_numeric) {
                out.appendFmt("({s} >= {s})", .{ l, r })?;
            } else {
                out.appendFmt("cp_gte({s}, {s})", .{ l, r })?;
            }
        },
        .Mod => {
            const is_unsigned = l_ty != NO_NODE && switch (cg.pool.getType(l_ty)) {
                .U8, .U16, .U32, .U64, .U128, .USize => true,
                else => false,
            };
            const is_signed_or_float = l_ty != NO_NODE && switch (cg.pool.getType(l_ty)) {
                .I8, .I16, .I32, .I64, .I128, .ISize, .F32, .F64 => true,
                else => false,
            };
            if (is_unsigned) {
                out.appendFmt("({s} % {s})", .{ l, r })?;
            } else if (is_signed_or_float) {
                out.appendFmt("@rem({s}, {s})", .{ l, r })?;
            } else {
                const mid = cg.nextTmp();
                out.appendFmt(
                    "(blk_mod_{d}: {{ const __ml_{d} = {s}; const __mr_{d} = {s}; const __mT_{d} = @TypeOf(__ml_{d}); break :blk_mod_{d} if (comptime (@typeInfo(__mT_{d}) == .int and @typeInfo(__mT_{d}).int.signedness == .signed) or @typeInfo(__mT_{d}) == .float) @rem(__ml_{d}, __mr_{d}) else (__ml_{d} % __mr_{d}); }})",
                    .{ mid, mid, l, mid, r, mid, mid, mid, mid, mid, mid, mid, mid, mid, mid },
                )?;
            }
        },
        .BitAnd => out.appendFmt("({s} & {s})", .{ l, r })?,
        .BitOr => out.appendFmt("({s} | {s})", .{ l, r })?,
        .BitXor => out.appendFmt("({s} ^ {s})", .{ l, r })?,
        .Shl => out.appendFmt("cp_shl({s}, {s})", .{ l, r })?,
        .Shr => out.appendFmt("cp_shr({s}, {s})", .{ l, r })?,
        .LogicalAnd => out.appendFmt("({s} and {s})", .{ l, r })?,
        .LogicalOr => {
            if (right != NO_NODE) {
                switch (cg.pool.getExpr(right)) {
                    .Continue => {
                        const id = cg.nextLambda();
                        out.appendFmt("(blk_{d}: {{ if (!({s})) continue; break :blk_{d} true; }})", .{ id, l, id })?;
                        return;
                    },
                    .Break => |sb| {
                        const id = cg.nextLambda();
                        if (sb.value != NO_NODE) {
                            let vc = emitExprToOwned(cg, sb.value)?;
                            out.appendFmt("(blk_{d}: {{ if (!({s})) break {s}; break :blk_{d} true; }})", .{ id, l, vc.asSlice(), id })?;
                        } else {
                            out.appendFmt("(blk_{d}: {{ if (!({s})) break; break :blk_{d} true; }})", .{ id, l, id })?;
                        }
                        return;
                    },
                    .Return => |sr| {
                        const id = cg.nextLambda();
                        let ret_stmt = buildRetStmtForFallback(cg, sr.value)?;
                        out.appendFmt("(blk_{d}: {{ if (!({s})) {{ {s} }}; break :blk_{d} true; }})", .{ id, l, ret_stmt.asSlice(), id })?;
                        return;
                    },
                    else => {},
                }
            }
            if (isErrSetExprStr(cg, l) || isErrSetExprStr(cg, r)) {
                out.appendFmt("({s} || {s})", .{ l, r })?;
            } else {
                out.appendFmt("({s} or {s})", .{ l, r })?;
            }
        },
        .Assign => {
            let is_discard = false;
            if (left != NO_NODE) {
                switch (cg.pool.getExpr(left)) {
                    .Ident => |id| {
                        is_discard = std.mem.eql(u8, cg.astIdentText(id), "_");
                    },
                    else => {},
                }
            }
            if (is_discard) {
                out.appendFmt("_ = {s}", .{r})?;
            } else {
                out.appendFmt("{s} = {s}", .{ l, r })?;
            }
        },
        .Repeat => {
            out.appendFmt(
                "(comptime blk: {{ const _src = {s}; const _n: usize = {s}; const _info = @typeInfo(@TypeOf(_src)); if (_info == .pointer and _info.pointer.size == .one and @typeInfo(_info.pointer.child) == .array) {{ const _arr = _src.*; const _ai = @typeInfo(_info.pointer.child).array; const _tot = _ai.len * _n; if (_ai.sentinel_ptr) |_sp| {{ const _s = @as(*const _ai.child, @ptrCast(@alignCast(_sp))).*; var _out: [_tot : _s]_ai.child = undefined; for (0.._n) |_i| {{ @memcpy(_out[_i * _ai.len .. (_i + 1) * _ai.len], _arr[0.._ai.len]); }} _out[_tot] = _s; const _res = _out; break :blk &_res; }} else {{ var _out: [_tot]_ai.child = undefined; for (0.._n) |_i| {{ @memcpy(_out[_i * _ai.len .. (_i + 1) * _ai.len], _arr[0.._ai.len]); }} const _res = _out; break :blk &_res; }} }} else if (_info == .pointer and _info.pointer.size == .slice) {{ const _E = _info.pointer.child; const _tot = _src.len * _n; var _out: [_tot]_E = undefined; for (0.._n) |_i| {{ @memcpy(_out[_i * _src.len .. (_i + 1) * _src.len], _src); }} const _res = _out; break :blk &_res; }} else {{ const _ai = _info.array; const _tot = _ai.len * _n; var _out: [_tot]_ai.child = undefined; for (0.._n) |_i| {{ @memcpy(_out[_i * _ai.len .. (_i + 1) * _ai.len], _src[0.._ai.len]); }} break :blk _out; }} }})",
                .{ l, r },
            )?;
        },
        else => {
            const sym: []const u8 = switch (op) {
                .Sub => "-",
                .Mul => "*",
                .Div => "/",
                .WrappingAdd => "+%",
                .WrappingSub => "-%",
                .WrappingMul => "*%",
                .SaturatingAdd => "+|",
                .SaturatingSub => "-|",
                .SaturatingMul => "*|",
                .SaturatingShl => "<<|",
                .Concat => "++",
                else => "",
            };
            out.appendFmt("({s} {s} {s})", .{ l, sym, r })?;
        },
    }
}

fn emitCastExpr(
    cg: *Codegen,
    cast_expr_id: ExprId,
    expr: ExprId,
    target_ty: TypeId,
    out: *OwnedBytes,
): RaiiColError!void {
    if (expr != NO_NODE) {
        switch (cg.pool.getExpr(expr)) {
            .Ident => |id| {
                * = cg.uninitialized_vars.remove(cg.astIdentText(id));
            },
            else => {},
        }
    }

    let resolved_ty = target_ty;
    if (target_ty != NO_NODE) {
        switch (cg.pool.getType(target_ty)) {
            .RawPtr => |rp| {
                const is_any = rp.inner != NO_NODE && switch (cg.pool.getType(rp.inner)) {
                    .Any => true,
                    else => false,
                };
                if (is_any) {
                    const inf = inferCpType(cg, cast_expr_id)?;
                    if (inf != NO_NODE) resolved_ty = inf;
                }
            },
            else => {},
        }
    }

    let target_zig_buf = mapTypeToOwned(cg, resolved_ty)?;
    const target_zig_ty = target_zig_buf.asSlice();
    const resolved_ty_base = resolveTypeAliasDeep(cg, resolved_ty);
    const is_target_int = isIntCastTy(cg, resolved_ty_base);

    if (expr != NO_NODE) {
        switch (cg.pool.getExpr(expr)) {
            .Borrow => |b| {
                let inner_code = emitExprToOwned(cg, b.expr)?;
                let is_class_ref = false;
                if (b.expr != NO_NODE) {
                    switch (cg.pool.getExpr(b.expr)) {
                        .Ident => |id| {
                            const vty = cg.var_types.get(cg.astIdentText(id)) orelse NO_NODE;
                            if (vty != NO_NODE) is_class_ref = isZigHeapPtrType(cg, vty);
                        },
                        else => {},
                    }
                }
                const target_is_slice = isZigSliceStr(target_zig_ty);
                if (is_target_int) {
                    if (std.mem.eql(u8, target_zig_ty, "usize")) {
                        if (is_class_ref) {
                            out.appendFmt("@intFromPtr({s})", .{inner_code.asSlice()})?;
                        } else {
                            out.appendFmt("@intFromPtr(&({s}))", .{inner_code.asSlice()})?;
                        }
                    } else {
                        if (is_class_ref) {
                            out.appendFmt("cp_cast_int({s}, @intFromPtr({s}))", .{ target_zig_ty, inner_code.asSlice() })?;
                        } else {
                            out.appendFmt("cp_cast_int({s}, @intFromPtr(&({s})))", .{ target_zig_ty, inner_code.asSlice() })?;
                        }
                    }
                } else if (target_is_slice) {
                    out.appendFmt("@as({s}, &({s}))", .{ target_zig_ty, inner_code.asSlice() })?;
                } else if (is_class_ref
                    && resolved_ty != NO_NODE
                    && switch (cg.pool.getType(resolved_ty)) { .RawPtr => |rp| rp.depth == 1, else => false })
                {
                    out.appendFmt("@as({s}, @ptrCast(@alignCast({s})))", .{ target_zig_ty, inner_code.asSlice() })?;
                } else {
                    out.appendFmt("@as({s}, @ptrCast(@alignCast(&({s}))))", .{ target_zig_ty, inner_code.asSlice() })?;
                }
                return;
            },
            else => {},
        }
    }

    let inner_code_buf = emitExprToOwned(cg, expr)?;
    const inner_code = inner_code_buf.asSlice();
    const src_ty = inferCpType(cg, expr)?;
    const src_ty_base = if (src_ty != NO_NODE) resolveTypeAliasDeep(cg, src_ty) else NO_NODE;

    const is_src_float = isFloatCastTy(cg, src_ty_base);
    const is_src_int = isIntCastTy(cg, src_ty_base);
    let is_src_ptr = false;
    if (src_ty_base != NO_NODE) {
        switch (cg.pool.getType(src_ty_base)) {
            .RawPtr, .ManyRawPtr, .CPtr, .SentinelPtr, .CStr => { is_src_ptr = true; },
            .BorrowType => |bt| {
                const u = unwrapAligned(cg, bt.inner);
                is_src_ptr = !(u != NO_NODE && switch (cg.pool.getType(u)) {
                    .Array, .String, .SentinelSlice => true,
                    else => false,
                });
            },
            else => {},
        }
    }
    const is_target_float = isFloatCastTy(cg, resolved_ty_base);
    let is_target_slice = isZigSliceStr(target_zig_ty);
    if (!is_target_slice && resolved_ty_base != NO_NODE) {
        switch (cg.pool.getType(resolved_ty_base)) {
            .Array, .SentinelSlice, .String => { is_target_slice = true; },
            .BorrowType => |bt| {
                const u = unwrapAligned(cg, bt.inner);
                is_target_slice = u != NO_NODE && switch (cg.pool.getType(u)) {
                    .Array, .SentinelSlice, .String => true,
                    else => false,
                };
            },
            else => {},
        }
    }
    const is_target_ptr = !is_target_slice
        && resolved_ty_base != NO_NODE
        && switch (cg.pool.getType(resolved_ty_base)) {
            .RawPtr, .ManyRawPtr, .CPtr, .SentinelPtr, .CStr, .BorrowType => true,
            else => false,
        };
    const is_src_enum = src_ty_base != NO_NODE && switch (cg.pool.getType(src_ty_base)) {
        .Ref => |id| cg.enum_defs.contains(cg.astIdentText(id)),
        else => false,
    };
    const is_target_enum = resolved_ty_base != NO_NODE && switch (cg.pool.getType(resolved_ty_base)) {
        .Ref => |id| cg.enum_defs.contains(cg.astIdentText(id)),
        else => false,
    };
    const is_target_fn = resolved_ty_base != NO_NODE && switch (cg.pool.getType(resolved_ty_base)) {
        .Fn, .CFn => true,
        else => false,
    };

    if (is_target_int) {
        if (is_src_float) {
            out.appendFmt("@as({s}, @intFromFloat({s}))", .{ target_zig_ty, inner_code })?;
        } else if (is_src_ptr) {
            if (std.mem.eql(u8, target_zig_ty, "usize")) {
                out.appendFmt("@intFromPtr({s})", .{inner_code})?;
            } else {
                out.appendFmt("cp_cast_int({s}, @intFromPtr({s}))", .{ target_zig_ty, inner_code })?;
            }
        } else if (is_src_enum) {
            out.appendFmt("cp_cast_int({s}, @intFromEnum({s}))", .{ target_zig_ty, inner_code })?;
        } else if (std.mem.startsWith(u8, inner_code, "@intCast(")
            || std.mem.startsWith(u8, inner_code, "@truncate(")
            || std.mem.startsWith(u8, inner_code, "@bitCast(")
            || std.mem.startsWith(u8, inner_code, "@enumFromInt(")
            || std.mem.startsWith(u8, inner_code, "@ptrFromInt(")
            || std.mem.startsWith(u8, inner_code, "@ptrCast(")
            || std.mem.startsWith(u8, inner_code, "@floatCast(")
            || std.mem.startsWith(u8, inner_code, "@intFromFloat("))
        {
            out.appendFmt("@as({s}, {s})", .{ target_zig_ty, inner_code })?;
        } else if (cg.is_comptime) {
            out.appendFmt(
                "(if (@typeInfo(@TypeOf({s})) == .@\"enum\") cp_cast_int({s}, @intFromEnum({s})) else if (@typeInfo(@TypeOf({s})) == .pointer and @typeInfo(@TypeOf({s})).pointer.size != .slice) cp_cast_int({s}, @intFromPtr({s})) else cp_cast_int({s}, {s}))",
                .{ inner_code, target_zig_ty, inner_code, inner_code, inner_code, target_zig_ty, inner_code, target_zig_ty, inner_code },
            )?;
        } else {
            out.appendFmt(
                "(if (comptime @typeInfo(@TypeOf({s})) == .@\"enum\") cp_cast_int({s}, @intFromEnum({s})) else if (comptime @typeInfo(@TypeOf({s})) == .pointer and @typeInfo(@TypeOf({s})).pointer.size != .slice) cp_cast_int({s}, @intFromPtr({s})) else cp_cast_int({s}, {s}))",
                .{ inner_code, target_zig_ty, inner_code, inner_code, inner_code, target_zig_ty, inner_code, target_zig_ty, inner_code },
            )?;
        }
    } else if (is_target_float) {
        if (std.mem.startsWith(u8, inner_code, "@bitCast(")
            || std.mem.startsWith(u8, inner_code, "@floatFromInt("))
        {
            out.appendFmt("@as({s}, {s})", .{ target_zig_ty, inner_code })?;
        } else {
            out.appendFmt("cp_cast_float({s}, {s})", .{ target_zig_ty, inner_code })?;
        }
    } else if (is_target_ptr) {
        if (is_src_int) {
            out.appendFmt("@as({s}, @ptrFromInt(@as(usize, @truncate({s}))))", .{ target_zig_ty, inner_code })?;
        } else if (is_src_ptr) {
            if (std.mem.startsWith(u8, inner_code, "@ptrCast(@alignCast(") || std.mem.startsWith(u8, inner_code, "@alignCast(")) {
                out.appendFmt("@as({s}, {s})", .{ target_zig_ty, inner_code })?;
            } else if (std.mem.startsWith(u8, inner_code, "@ptrCast(")) {
                out.appendFmt("@as({s}, @alignCast({s}))", .{ target_zig_ty, inner_code })?;
            } else out.appendFmt("@as({s}, @ptrCast(@alignCast({s})))", .{ target_zig_ty, inner_code })?;
        } else {
            let is_src_fixed_arr = src_ty_base != NO_NODE && switch (cg.pool.getType(src_ty_base)) {
                .FixedArray => true,
                .Ref => |id| isZigFixedArrayStr(cg.astIdentText(id)),
                else => false,
            };
            let is_src_slice = src_ty_base != NO_NODE && switch (cg.pool.getType(src_ty_base)) {
                .String, .Array, .SentinelSlice => true,
                else => false,
            };
            if (src_ty_base == NO_NODE) {
                let inf_z = inferZigExprType(cg, expr)?;
                if (isZigFixedArrayStr(inf_z.asSlice())) {
                    is_src_fixed_arr = true;
                } else if (loc := cg.getLocalZigType(inner_code)) {
                    if (isZigFixedArrayStr(loc)) is_src_fixed_arr = true;
                    if (isZigSliceStr(loc)) is_src_slice = true;
                }
                if (isZigSliceStr(inf_z.asSlice())) is_src_slice = true;
            }
            if (is_src_fixed_arr) {
                out.appendFmt("@as({s}, @ptrCast(&({s})))", .{ target_zig_ty, inner_code })?;
            } else if (is_src_slice) {
                out.appendFmt("@as({s}, @ptrCast(@alignCast({s}.ptr)))", .{ target_zig_ty, inner_code })?;
            } else if (std.mem.startsWith(u8, inner_code, "@ptrCast(@alignCast(") || std.mem.startsWith(u8, inner_code, "@alignCast(")) {
                out.appendFmt("@as({s}, {s})", .{ target_zig_ty, inner_code })?;
            } else if (std.mem.startsWith(u8, inner_code, "@ptrCast(")) {
                out.appendFmt("@as({s}, @alignCast({s}))", .{ target_zig_ty, inner_code })?;
            } else out.appendFmt("@as({s}, @ptrCast(@alignCast({s})))", .{ target_zig_ty, inner_code })?;
        }
    } else if (is_target_enum) {
        let is_src_union = false;
        if (src_ty != NO_NODE) {
            switch (cg.pool.getType(src_ty)) {
                .Ref => |id| {
                    if (cid := cg.class_defs.get(cg.astIdentText(id))) {
                        is_src_union = cg.pool.getClass(cid).is_union;
                    }
                },
                else => {},
            }
        }
        if (std.mem.startsWith(u8, inner_code, "@enumFromInt(") || is_src_union || is_src_enum) {
            out.appendFmt("@as({s}, {s})", .{ target_zig_ty, inner_code })?;
        } else if (is_src_int) {
            out.appendFmt("@as({s}, @enumFromInt({s}))", .{ target_zig_ty, inner_code })?;
        } else if (cg.is_comptime) {
            out.appendFmt(
                "(if (@typeInfo(@TypeOf({s})) == .int or @typeInfo(@TypeOf({s})) == .comptime_int) @as({s}, @enumFromInt({s})) else @as({s}, {s}))",
                .{ inner_code, inner_code, target_zig_ty, inner_code, target_zig_ty, inner_code },
            )?;
        } else {
            out.appendFmt(
                "(if (comptime @typeInfo(@TypeOf({s})) == .int or @typeInfo(@TypeOf({s})) == .comptime_int) @as({s}, @enumFromInt({s})) else @as({s}, {s}))",
                .{ inner_code, inner_code, target_zig_ty, inner_code, target_zig_ty, inner_code },
            )?;
        }
    } else if (is_target_fn) {
        out.appendFmt("@as({s}, @ptrCast({s}))", .{ target_zig_ty, inner_code })?;
    } else if (resolved_ty_base != NO_NODE && switch (cg.pool.getType(resolved_ty_base)) { .Any => true, else => false }) {
        if (std.mem.startsWith(u8, inner_code, "@ptrCast(@alignCast(") || std.mem.startsWith(u8, inner_code, "@alignCast(")) {
            out.appendFmt("@as({s}, {s})", .{ target_zig_ty, inner_code })?;
        } else out.appendFmt("@as({s}, @ptrCast(@alignCast({s})))", .{ target_zig_ty, inner_code })?;
    } else {
        let is_unresolved_ref = false;
        if (resolved_ty_base != NO_NODE && !isVectorType(cg, resolved_ty_base)) {
            switch (cg.pool.getType(resolved_ty_base)) {
                .Ref => |id| {
                    const sym = cg.astIdentText(id);
                    is_unresolved_ref = !cg.class_defs.contains(sym) && !cg.trait_defs.contains(sym);
                },
                else => {},
            }
        }
        if (is_unresolved_ref) {
        if (std.mem.startsWith(u8, inner_code, "@enumFromInt(")
            || std.mem.startsWith(u8, inner_code, "@truncate(")
            || std.mem.startsWith(u8, inner_code, "@intCast(")
            || std.mem.startsWith(u8, inner_code, "@bitCast(")
            || std.mem.startsWith(u8, inner_code, "@ptrCast(")
            || std.mem.startsWith(u8, inner_code, "@ptrFromInt(")
            || std.mem.startsWith(u8, inner_code, "@splat("))
        {
            out.appendFmt("@as({s}, {s})", .{ target_zig_ty, inner_code })?;
        } else if (cg.is_comptime) {
            out.appendFmt(
                "(if (@typeInfo({s}) == .@\"enum\" and (@typeInfo(@TypeOf({s})) == .int or @typeInfo(@TypeOf({s})) == .comptime_int)) @as({s}, @enumFromInt({s})) else if (@typeInfo({s}) == .int) (if (@typeInfo(@TypeOf({s})) == .@\"enum\") cp_cast_int({s}, @intFromEnum({s})) else if (@typeInfo(@TypeOf({s})) == .pointer and @typeInfo(@TypeOf({s})).pointer.size != .slice) cp_cast_int({s}, @intFromPtr({s})) else cp_cast_int({s}, {s})) else if (@typeInfo({s}) == .float) cp_cast_float({s}, {s}) else @as({s}, {s}))",
                .{
                    target_zig_ty, inner_code, inner_code, target_zig_ty, inner_code,
                    target_zig_ty, inner_code, target_zig_ty, inner_code, inner_code,
                    inner_code, target_zig_ty, inner_code, target_zig_ty, inner_code,
                    target_zig_ty, target_zig_ty, inner_code, target_zig_ty, inner_code,
                },
            )?;
        } else {
            out.appendFmt(
                "(if (comptime @typeInfo({s}) == .@\"enum\" and (@typeInfo(@TypeOf({s})) == .int or @typeInfo(@TypeOf({s})) == .comptime_int)) @as({s}, @enumFromInt({s})) else if (comptime @typeInfo({s}) == .int) (if (comptime @typeInfo(@TypeOf({s})) == .@\"enum\") cp_cast_int({s}, @intFromEnum({s})) else if (comptime @typeInfo(@TypeOf({s})) == .pointer and @typeInfo(@TypeOf({s})).pointer.size != .slice) cp_cast_int({s}, @intFromPtr({s})) else cp_cast_int({s}, {s})) else if (comptime @typeInfo({s}) == .float) cp_cast_float({s}, {s}) else @as({s}, {s}))",
                .{
                    target_zig_ty, inner_code, inner_code, target_zig_ty, inner_code,
                    target_zig_ty, inner_code, target_zig_ty, inner_code, inner_code,
                    inner_code, target_zig_ty, inner_code, target_zig_ty, inner_code,
                    target_zig_ty, target_zig_ty, inner_code, target_zig_ty, inner_code,
                },
            )?;
        }
        } else if (resolved_ty_base != NO_NODE && switch (cg.pool.getType(resolved_ty_base)) { .Bool => true, else => false }) {
            if (cg.is_comptime) {
                out.appendFmt("(if (@typeInfo(@TypeOf({s})) == .bool) {s} else ({s} != 0))", .{ inner_code, inner_code, inner_code })?;
            } else {
                out.appendFmt("(if (comptime @typeInfo(@TypeOf({s})) == .bool) {s} else ({s} != 0))", .{ inner_code, inner_code, inner_code })?;
            }
        } else {
            out.appendFmt("@as({s}, {s})", .{ target_zig_ty, inner_code })?;
        }
    }
}
