// cpc_cp/src/codegen/stmt_var.cp
// Variable declaration emission (`emitVarDeclImpl`), tuple/object destructuring,
// expected-type literal lowering (tuples, fixed arrays, fields), bare-dot error
// return disambiguation, and self-value return lowering.
// Source parity: `cpc/src/codegen/stmt.rs` (`Stmt::Var` + expected-type helpers).

import std from "std";
import { OwnedBytes, ManagedVec, ManagedStringMap, RaiiColError } from "cap:col";
import { Span, NO_NODE } from "../span.cp";
import {
    IdRange, Ident, TypeAliasDecl, VarDeclId, VarDeclKind,
    Pattern, DestructureMode, TypeId, TypeNode, ErrorType, ArraySize,
    ExprId, Lit,
} from "../ast.cp";
import { ReceiverMode } from "./prelude.cp";
import { Codegen, CgStr } from "./state.cp";
import { escapeZigIdent, appendEscapedZigIdent, isAllCapsConstIdent, lowerStructBody } from "./zig_escape.cp";
import {
    isCopyType, isRawPtrOrBorrowType, typeHasRelease, typeHasErrRelease,
    currentFnReturnsErrorUnion, isNativeErrorUnionErr, mapErrorType,
    fixedOrVecElemType, verifyErrorTypeCompatibility,
} from "./types_meta.cp";
import { mapTypeToOwned, mapTypeToZig } from "./types_map.cp";
import { inferCpType } from "./types_infer.cp";
import { inferZigType } from "./types_infer_zig.cp";
import {
    extractRaiiMoveSource, isZigHeapPtrType, isNonOwningContainerAccessorExpr,
    emitVarRaiiDeferImpl, emitMoveDropFlag,
} from "./borrow_raii.cp";
import { extractExprBorrowInfo, extractMemberPath } from "./borrow_check.cp";
import { emitExprToOwned } from "./expr/mod.cp";
import {
    isUntypedNumericLit, numericTargetZigTypeForIfLit, tryEmitRuntimeIfWithNumericType,
} from "./expr/control.cp";
import { isVoidValueZigMapType, isVoidValueZigMapInit } from "./expr/call_spawn.cp";
import { isTypeExpr } from "./expr/error_flow.cp";

// ============================================================================
// Expected-Type Literal Helpers (Tuples, Fixed Arrays, Fields)
// ============================================================================

pub fn unwrapTargetTuple(cg: *Codegen, ty_id: TypeId): IdRange? {
    let cur = ty_id;
    let depth: usize = 0;
    while (cur != NO_NODE && depth < 12) : (depth += 1) {
        switch (cg.pool.getType(cur)) {
            .Tuple => |elems| return elems,
            .Optional => |inner| { cur = inner; },
            .ErrorUnion => |inner| { cur = inner; },
            .ResultType => |rt| { cur = rt.ok_ty; },
            .Ref => |id| {
                if (ta_id := cg.type_aliases.get(cg.astIdentText(id))) {
                    cur = cg.pool.getTypeAlias(ta_id).target_ty;
                } else {
                    return null;
                }
            },
            else => return null,
        }
    }
    return null;
}

pub struct FixedArrayTarget {
    pub elem: TypeId = NO_NODE,
    pub size: ArraySize = ArraySize{ Literal: 0 },
}

pub fn unwrapTargetFixedArray(cg: *Codegen, ty_id: TypeId): FixedArrayTarget? {
    let cur = ty_id;
    let depth: usize = 0;
    while (cur != NO_NODE && depth < 12) : (depth += 1) {
        switch (cg.pool.getType(cur)) {
            .FixedArray => |fa| return FixedArrayTarget{ elem: fa.elem, size: fa.size },
            .Optional => |inner| { cur = inner; },
            .ErrorUnion => |inner| { cur = inner; },
            .ResultType => |rt| { cur = rt.ok_ty; },
            .Ref => |id| {
                if (ta_id := cg.type_aliases.get(cg.astIdentText(id))) {
                    cur = cg.pool.getTypeAlias(ta_id).target_ty;
                } else {
                    return null;
                }
            },
            else => return null,
        }
    }
    return null;
}

fn appendArraySize(cg: *Codegen, sz: ArraySize, out: *OwnedBytes): RaiiColError!void {
    switch (sz) {
        .Literal => |n| out.appendFmt("{d}", .{n})?,
        .Ident => |id| out.appendSlice(cg.astIdentText(id))?,
        .Expr => |sr| out.appendSlice(cg.astStrText(sr))?,
    }
}

pub fn emitExprWithExpectedTuple(
    cg: *Codegen,
    expr_id: ExprId,
    target_ty: TypeId,
): RaiiColError!(OwnedBytes?) {
    if (expr_id == NO_NODE) return null;
    const elems_r_opt = unwrapTargetTuple(cg, target_ty);
    if (elems_r := elems_r_opt) {
        switch (cg.pool.getExpr(expr_id)) {
            .Array => |arr_r| {
                const elem_ids = cg.pool.getIdSlice(arr_r);
                const ty_ids = cg.pool.getIdSlice(elems_r);
                if (elem_ids.len != ty_ids.len) return null;
                let out = OwnedBytes.init(cg.alloc);
                out.appendSlice(".{ ")?;
                let i: usize = 0;
                while (i < elem_ids.len) : (i += 1) {
                    if (i > 0) out.appendSlice(", ")?;
                    if (nested := emitExprWithExpectedTuple(cg, elem_ids[i], ty_ids[i])?) {
                        out.appendSlice(nested.asSlice())?;
                    } else if (nested_fa := emitExprWithExpectedFixedArray(cg, elem_ids[i], ty_ids[i])?) {
                        out.appendSlice(nested_fa.asSlice())?;
                    } else {
                        const old_el = cg.expected_array_elem_type;
                        const old_fa = cg.expected_fixed_array;
                        const fel = fixedOrVecElemType(cg, ty_ids[i])?;
                        if (fel != NO_NODE) {
                            cg.expected_array_elem_type = fel;
                            cg.expected_fixed_array = switch (cg.pool.getType(ty_ids[i])) {
                                .FixedArray => true,
                                else => false,
                            };
                        } else if (ty_ids[i] != NO_NODE) {
                            switch (cg.pool.getType(ty_ids[i])) {
                                .Array => |a_el| {
                                    cg.expected_array_elem_type = a_el;
                                    cg.expected_fixed_array = false;
                                },
                                else => {
                                    cg.expected_array_elem_type = NO_NODE;
                                    cg.expected_fixed_array = false;
                                },
                            }
                        }
                        const code = emitExprToOwned(cg, elem_ids[i])?;
                        cg.expected_array_elem_type = old_el;
                        cg.expected_fixed_array = old_fa;
                        out.appendSlice(code.asSlice())?;
                    }
                }
                out.appendSlice(" }")?;
                return out;
            },
            else => {},
        }
    }
    return null;
}

pub fn emitExprWithExpectedFixedArray(
    cg: *Codegen,
    expr_id: ExprId,
    target_ty: TypeId,
): RaiiColError!(OwnedBytes?) {
    if (expr_id == NO_NODE) return null;
    const fa_opt = unwrapTargetFixedArray(cg, target_ty);
    if (fa := fa_opt) {
        switch (cg.pool.getExpr(expr_id)) {
            .Array => |arr_r| {
                const elem_ids = cg.pool.getIdSlice(arr_r);
                switch (fa.size) {
                    .Literal => |exp_len| {
                        if (elem_ids.len != exp_len) return null;
                    },
                    else => {},
                }
                const elem_zig = mapTypeToOwned(cg, fa.elem)?;
                let out = OwnedBytes.init(cg.alloc);
                out.appendByte('[')?;
                appendArraySize(cg, fa.size, &out)?;
                out.appendByte(']')?;
                out.appendSlice(elem_zig.asSlice())?;
                if (elem_ids.len == 0) {
                    out.appendSlice("{}")?;
                    return out;
                }
                out.appendSlice("{ ")?;
                let i: usize = 0;
                while (i < elem_ids.len) : (i += 1) {
                    if (i > 0) out.appendSlice(", ")?;
                    if (nested := emitExprWithExpectedFixedArray(cg, elem_ids[i], fa.elem)?) {
                        out.appendSlice(nested.asSlice())?;
                    } else if (nested_tup := emitExprWithExpectedTuple(cg, elem_ids[i], fa.elem)?) {
                        out.appendSlice(nested_tup.asSlice())?;
                    } else {
                        const old_el = cg.expected_array_elem_type;
                        const old_fa = cg.expected_fixed_array;
                        const fel = fixedOrVecElemType(cg, fa.elem)?;
                        if (fel != NO_NODE) {
                            cg.expected_array_elem_type = fel;
                            cg.expected_fixed_array = switch (cg.pool.getType(fa.elem)) {
                                .FixedArray => true,
                                else => false,
                            };
                        } else if (fa.elem != NO_NODE) {
                            switch (cg.pool.getType(fa.elem)) {
                                .Array => |a_el| {
                                    cg.expected_array_elem_type = a_el;
                                    cg.expected_fixed_array = false;
                                },
                                else => {
                                    cg.expected_array_elem_type = NO_NODE;
                                    cg.expected_fixed_array = false;
                                },
                            }
                        }
                        const code = emitExprToOwned(cg, elem_ids[i])?;
                        cg.expected_array_elem_type = old_el;
                        cg.expected_fixed_array = old_fa;
                        out.appendSlice(code.asSlice())?;
                    }
                }
                out.appendSlice(" }")?;
                return out;
            },
            .ArrayRepeat => |ar| {
                const elem_zig = mapTypeToOwned(cg, fa.elem)?;
                const old_el = cg.expected_array_elem_type;
                const old_fa = cg.expected_fixed_array;
                const fel = fixedOrVecElemType(cg, fa.elem)?;
                if (fel != NO_NODE) {
                    cg.expected_array_elem_type = fel;
                    cg.expected_fixed_array = switch (cg.pool.getType(fa.elem)) {
                        .FixedArray => true,
                        else => false,
                    };
                } else {
                    cg.expected_array_elem_type = NO_NODE;
                    cg.expected_fixed_array = false;
                }
                let val_code = OwnedBytes.init(cg.alloc);
                if (nested := emitExprWithExpectedFixedArray(cg, ar.val, fa.elem)?) {
                    val_code.appendSlice(nested.asSlice())?;
                } else if (nested_tup := emitExprWithExpectedTuple(cg, ar.val, fa.elem)?) {
                    val_code.appendSlice(nested_tup.asSlice())?;
                } else {
                    const vc = emitExprToOwned(cg, ar.val)?;
                    val_code.appendSlice(vc.asSlice())?;
                }
                cg.expected_array_elem_type = NO_NODE;
                cg.expected_fixed_array = false;
                const count_code = emitExprToOwned(cg, ar.count)?;
                cg.expected_array_elem_type = old_el;
                cg.expected_fixed_array = old_fa;
                let out = OwnedBytes.init(cg.alloc);
                out.appendFmt(
                    "@as([{s}]{s}, @splat(@as({s}, {s})))",
                    .{ count_code.asSlice(), elem_zig.asSlice(), elem_zig.asSlice(), val_code.asSlice() },
                )?;
                return out;
            },
            else => {},
        }
    }
    return null;
}

pub fn emitExprWithExpectedFieldType(
    cg: *Codegen,
    expr_id: ExprId,
    field_ty: TypeId,
): RaiiColError!OwnedBytes {
    if (field_ty != NO_NODE && expr_id != NO_NODE) {
        const is_void = switch (cg.pool.getType(field_ty)) {
            .Void => true,
            .Ref => |id| std.mem.eql(u8, cg.astIdentText(id), "void"),
            else => false,
        };
        if (is_void) {
            switch (cg.pool.getExpr(expr_id)) {
                .Object => |fids| {
                    if (fids.isEmpty()) return OwnedBytes.fromSlice(cg.alloc, "{}");
                },
                else => {},
            }
        }
    }
    if (fixed := emitExprWithExpectedFixedArray(cg, expr_id, field_ty)?) {
        return fixed;
    }
    if (tup := emitExprWithExpectedTuple(cg, expr_id, field_ty)?) {
        return tup;
    }
    const old_el = cg.expected_array_elem_type;
    const old_fa = cg.expected_fixed_array;
    cg.expected_fixed_array = false;
    if (fa := unwrapTargetFixedArray(cg, field_ty)) {
        cg.expected_array_elem_type = fa.elem;
        cg.expected_fixed_array = true;
    } else if (field_ty != NO_NODE) {
        switch (cg.pool.getType(field_ty)) {
            .Array => |elem| { cg.expected_array_elem_type = elem; },
            else => {},
        }
    }
    const code = emitExprToOwned(cg, expr_id)?;
    cg.expected_array_elem_type = old_el;
    cg.expected_fixed_array = old_fa;
    return code;
}

// ============================================================================
// Statement Classification Helpers
// ============================================================================

pub fn isTypeNamespaceExpr(cg: *Codegen, expr_id: ExprId): bool {
    if (expr_id == NO_NODE) return false;
    switch (cg.pool.getExpr(expr_id)) {
        .TypeVal => return true,
        .Builtin => |b| return std.mem.eql(u8, cg.astStrText(b.name), "@import"),
        .Zig => |z| {
            const t = std.mem.trimStart(u8, cg.astStrText(z.code), " \t\r\n");
            return std.mem.startsWith(u8, t, "struct")
                || std.mem.startsWith(u8, t, "union")
                || std.mem.startsWith(u8, t, "enum")
                || std.mem.startsWith(u8, t, "packed ")
                || std.mem.startsWith(u8, t, "extern ")
                || std.mem.startsWith(u8, t, "opaque ");
        },
        .If => |ifid| {
            const i = cg.pool.getIfExpr(ifid);
            return isTypeNamespaceExpr(cg, i.cons)
                || (i.alt != NO_NODE && isTypeNamespaceExpr(cg, i.alt));
        },
        .ComptimeExpr => |e| return isTypeNamespaceExpr(cg, e),
        .Comptime => |b| {
            const sids = cg.pool.getIdSlice(b.body);
            if (sids.len == 0) return false;
            switch (cg.pool.getStmt(sids[sids.len - 1])) {
                .Expr => |e| return isTypeNamespaceExpr(cg, e),
                else => return false,
            }
        },
        else => return false,
    }
}

pub fn shouldLowerBareDotReturnAsError(
    cg: *Codegen,
    variant: []const u8,
    fn_ok: TypeId,
    fn_err: ErrorType,
): bool {
    let has_known_closed_err_set = false;
    switch (fn_err) {
        .Named => |id| {
            if (es_id := cg.error_sets.get(cg.astIdentText(id))) {
                const vids = cg.pool.getIdSlice(cg.pool.getErrorSet(es_id).variants);
                let i: usize = 0;
                while (i < vids.len) : (i += 1) {
                    if (std.mem.eql(u8, cg.astIdentText(cg.pool.getIdent(vids[i])), variant)) {
                        return true;
                    }
                }
                has_known_closed_err_set = true;
            }
        },
        .Union => |ur| {
            const uids = cg.pool.getIdSlice(ur);
            let all_known = uids.len > 0;
            let i: usize = 0;
            while (i < uids.len) : (i += 1) {
                const uname = cg.astIdentText(cg.pool.getIdent(uids[i]));
                if (es_id := cg.error_sets.get(uname)) {
                    const vids = cg.pool.getIdSlice(cg.pool.getErrorSet(es_id).variants);
                    let j: usize = 0;
                    while (j < vids.len) : (j += 1) {
                        if (std.mem.eql(u8, cg.astIdentText(cg.pool.getIdent(vids[j])), variant)) {
                            return true;
                        }
                    }
                } else {
                    all_known = false;
                }
            }
            has_known_closed_err_set = all_known;
        },
        else => {},
    }
    if (has_known_closed_err_set) return false;

    let ok_ty = fn_ok;
    let guard: usize = 0;
    while (ok_ty != NO_NODE && guard < 12) : (guard += 1) {
        switch (cg.pool.getType(ok_ty)) {
            .Optional => |inner| { ok_ty = inner; },
            .Ref => |id| {
                if (ta_id := cg.type_aliases.get(cg.astIdentText(id))) {
                    ok_ty = cg.pool.getTypeAlias(ta_id).target_ty;
                } else {
                    break;
                }
            },
            else => break,
        }
    }
    if (ok_ty != NO_NODE) {
        switch (cg.pool.getType(ok_ty)) {
            .Ref => |ok_id| {
                const full = cg.astIdentText(ok_id);
                const lt_opt = std.mem.indexOfScalar(u8, full, '<');
                const base = if (pos := lt_opt) full[0..pos] else full;
                const dot_opt = std.mem.lastIndexOfScalar(u8, base, '.');
                const leaf = if (dpos := dot_opt) base[dpos + 1 ..] else base;
                const en_opt = cg.enum_defs.get(base) orelse cg.enum_defs.get(leaf);
                if (en_id := en_opt) {
                    const vids = cg.pool.getIdSlice(cg.pool.getEnum(en_id).variants);
                    let i: usize = 0;
                    while (i < vids.len) : (i += 1) {
                        if (std.mem.eql(u8, cg.astIdentText(cg.pool.getEnumVariant(vids[i]).ident), variant)) {
                            return false;
                        }
                    }
                } else {
                    const cls_opt = cg.class_defs.get(base) orelse cg.class_defs.get(leaf);
                    if (cls_id := cls_opt) {
                        const fids = cg.pool.getIdSlice(cg.pool.getClass(cls_id).fields);
                        let i: usize = 0;
                        while (i < fids.len) : (i += 1) {
                            if (std.mem.eql(u8, cg.astIdentText(cg.pool.getField(fids[i]).ident), variant)) {
                                return false;
                            }
                        }
                    } else {
                        return false;
                    }
                }
            },
            else => {},
        }
    }
    return true;
}

pub fn tryEmitSelfValueReturn(
    cg: *Codegen,
    arg_id: ExprId,
    ret_ty: TypeId,
): RaiiColError!(OwnedBytes?) {
    if (arg_id == NO_NODE || ret_ty == NO_NODE) return null;
    let is_self_ident = false;
    switch (cg.pool.getExpr(arg_id)) {
        .Ident => |id| {
            const s = cg.astIdentText(id);
            is_self_ident = std.mem.eql(u8, s, "_") || std.mem.eql(u8, s, "this") || std.mem.eql(u8, s, "self");
        },
        else => {},
    }
    if (!is_self_ident) return null;
    if (cg.current_receiver_mode == ReceiverMode.Static) return null;
    if (cg.current_class_name.isEmpty()) return null;
    const c_name = cg.strSlice(cg.current_class_name);
    if (cg.ref_classes.contains(c_name)) return null;
    const is_value_type = cg.value_classes.contains(c_name)
        || cg.enum_defs.contains(c_name)
        || std.mem.eql(u8, c_name, "@This()");
    if (!is_value_type) return null;
    const self_z_opt = cg.getLocalZigType("self");
    if (self_z := self_z_opt) {
        if (self_z.len == 0 || self_z[0] != '*') return null;
    } else {
        return null;
    }
    let core_ty = ret_ty;
    while (core_ty != NO_NODE) {
        switch (cg.pool.getType(core_ty)) {
            .Optional => |inner| { core_ty = inner; },
            .ErrorUnion => |inner| { core_ty = inner; },
            .ResultType => |rt| { core_ty = rt.ok_ty; },
            else => break,
        }
    }
    if (core_ty == NO_NODE) return null;
    let is_self_val = false;
    switch (cg.pool.getType(core_ty)) {
        .Ref => |id| {
            const s = cg.astIdentText(id);
            const lt_opt = std.mem.indexOfScalar(u8, s, '<');
            const base = if (pos := lt_opt) s[0..pos] else s;
            is_self_val = std.mem.eql(u8, s, "Self")
                || std.mem.eql(u8, s, "@This()")
                || std.mem.eql(u8, s, c_name)
                || std.mem.eql(u8, base, c_name);
        },
        else => {},
    }
    if (!is_self_val) return null;
    const mapped = mapTypeToOwned(cg, core_ty)?;
    if (mapped.len > 0 && mapped.asSlice()[0] == '*') return null;
    if (cg.is_state_machine) return OwnedBytes.fromSlice(cg.alloc, "ctx.self.*")?;
    return OwnedBytes.fromSlice(cg.alloc, "self.*")?;
}

// ============================================================================
// Variable Declaration Emission (`emitVarDeclImpl`)
// ============================================================================

fn isNullExpr(cg: *Codegen, eid: ExprId): bool {
    if (eid == NO_NODE) return false;
    switch (cg.pool.getExpr(eid)) {
        .Lit => |l| {
            switch (l) {
                .Null => return true,
                else => return false,
            }
        },
        .Ident => |id| return std.mem.eql(u8, cg.astIdentText(id), "null"),
        else => return false,
    }
}

fn isCopyStructOrEnum(cg: *Codegen, ty_id: TypeId): bool {
    let cur = ty_id;
    while (cur != NO_NODE) {
        switch (cg.pool.getType(cur)) {
            .BorrowType => |bt| { cur = bt.inner; },
            else => break,
        }
    }
    if (cur == NO_NODE) return false;
    switch (cg.pool.getType(cur)) {
        .Ref => |id| {
            const sym = cg.astIdentText(id);
            if (cg.enum_defs.contains(sym)) return true;
            if (cid := cg.class_defs.get(sym)) {
                const cls = cg.pool.getClass(cid);
                if (cls.is_ref) return false;
                const metas = cg.pool.getIdSlice(cls.meta);
                let i: usize = 0;
                while (i < metas.len) : (i += 1) {
                    const m = cg.pool.getMetaItem(metas[i]);
                    const mn = cg.astIdentText(m.name);
                    if (std.mem.eql(u8, mn, "Copy")) return true;
                    if (std.mem.eql(u8, mn, "derive")) {
                        const aids = cg.pool.getIdSlice(m.args);
                        let j: usize = 0;
                        while (j < aids.len) : (j += 1) {
                            switch (cg.pool.getMetaArg(aids[j])) {
                                .Positional => |pe| {
                                    if (pe != NO_NODE) {
                                        switch (cg.pool.getExpr(pe)) {
                                            .Ident => |id2| {
                                                if (std.mem.eql(u8, cg.astIdentText(id2), "Copy")) return true;
                                            },
                                            else => {},
                                        }
                                    }
                                },
                                else => {},
                            }
                        }
                    }
                }
            }
            return false;
        },
        else => return false,
    }
}

fn setExpectedHintsForVarTy(cg: *Codegen, ty_id: TypeId): RaiiColError!void {
    cg.expected_fixed_array = false;
    if (ty_id == NO_NODE) return;
    let resolved_ty = ty_id;
    switch (cg.pool.getType(ty_id)) {
        .Ref => |id| {
            if (ta_id := cg.type_aliases.get(cg.astIdentText(id))) {
                resolved_ty = cg.pool.getTypeAlias(ta_id).target_ty;
            }
        },
        else => {},
    }
    const fel = fixedOrVecElemType(cg, resolved_ty)?;
    if (fel != NO_NODE) {
        cg.expected_array_elem_type = fel;
        if (resolved_ty != NO_NODE) {
            cg.expected_fixed_array = switch (cg.pool.getType(resolved_ty)) {
                .FixedArray => true,
                else => false,
            };
        }
    } else if (resolved_ty != NO_NODE) {
        switch (cg.pool.getType(resolved_ty)) {
            .Array => |elem| { cg.expected_array_elem_type = elem; },
            else => {},
        }
    }
    switch (cg.pool.getType(ty_id)) {
        .BoxDyn => |tr_id| { cg.expected_box_trait = cg.internStr(cg.astIdentText(tr_id))?; },
        .Optional => |inner| {
            if (inner != NO_NODE) {
                switch (cg.pool.getType(inner)) {
                    .BoxDyn => |tr_id| { cg.expected_box_trait = cg.internStr(cg.astIdentText(tr_id))?; },
                    else => {},
                }
            }
        },
        .ResultType => |rt| {
            if (rt.ok_ty != NO_NODE) {
                switch (cg.pool.getType(rt.ok_ty)) {
                    .BoxDyn => |tr_id| { cg.expected_box_trait = cg.internStr(cg.astIdentText(tr_id))?; },
                    else => {
                        switch (rt.err_ty) {
                            .BoxDyn => |tr_id| { cg.expected_box_trait = cg.internStr(cg.astIdentText(tr_id))?; },
                            else => {},
                        }
                    },
                }
            }
        },
        else => {},
    }
}

pub fn emitVarDeclImpl(cg: *Codegen, vd_id: VarDeclId): RaiiColError!void {
    const vd = cg.pool.getVarDecl(vd_id);
    if (vd.init_expr == NO_NODE) return;
    const init_id = vd.init_expr;

    const is_null_lit = isNullExpr(cg, init_id);
    if (is_null_lit && !cg.is_lib_mode) {
        if (vd.ty != NO_NODE) {
            const allows_null = switch (cg.pool.getType(vd.ty)) {
                .Optional => true,
                .ResultType => |rt| rt.ok_ty != NO_NODE && switch (cg.pool.getType(rt.ok_ty)) {
                    .Optional => true,
                    else => false,
                },
                .Ref => |id| std.mem.eql(u8, cg.astIdentText(id), "JsVal"),
                else => false,
            };
            if (!allows_null) {
                cg.reportErrorAt(vd.span, "Cannot assign 'null' to non-optional type")?;
            }
        } else {
            cg.reportErrorAt(vd.span, "Cannot assign 'null' without an explicit optional '?T' type annotation")?;
        }
    }

    const binfo = extractExprBorrowInfo(cg, init_id)?;
    const old_box_trait = cg.expected_box_trait;
    const old_array_elem = cg.expected_array_elem_type;
    const old_fixed_array = cg.expected_fixed_array;
    setExpectedHintsForVarTy(cg, vd.ty)?;

    let expr_code = OwnedBytes.init(cg.alloc);
    let handled_result = false;
    if (vd.ty != NO_NODE) {
        switch (cg.pool.getType(vd.ty)) {
            .ResultType => |rt| {
                handled_result = true;
                if (isNativeErrorUnionErr(cg, rt.err_ty)?) {
                    if (t_lit := emitExprWithExpectedTuple(cg, init_id, rt.ok_ty)?) {
                        expr_code.appendSlice(t_lit.asSlice())?;
                    } else if (fa_lit := emitExprWithExpectedFixedArray(cg, init_id, rt.ok_ty)?) {
                        expr_code.appendSlice(fa_lit.asSlice())?;
                    } else {
                        const ec = emitExprToOwned(cg, init_id)?;
                        expr_code.appendSlice(ec.asSlice())?;
                    }
                } else if (is_null_lit) {
                    expr_code.appendSlice(".{ .ok = null }")?;
                } else {
                    const init_ty = inferCpType(cg, init_id)?;
                    let raw_c = OwnedBytes.init(cg.alloc);
                    if (t_lit := emitExprWithExpectedTuple(cg, init_id, rt.ok_ty)?) {
                        raw_c.appendSlice(t_lit.asSlice())?;
                    } else if (fa_lit := emitExprWithExpectedFixedArray(cg, init_id, rt.ok_ty)?) {
                        raw_c.appendSlice(fa_lit.asSlice())?;
                    } else {
                        const ec = emitExprToOwned(cg, init_id)?;
                        raw_c.appendSlice(ec.asSlice())?;
                    }
                    let init_is_res = false;
                    if (init_ty != NO_NODE) {
                        switch (cg.pool.getType(init_ty)) {
                            .ResultType => |irt| {
                                init_is_res = true;
                                * = verifyErrorTypeCompatibility(cg, irt.err_ty, rt.err_ty)?;
                            },
                            else => {},
                        }
                    }
                    if (init_is_res) {
                        expr_code.appendSlice(raw_c.asSlice())?;
                    } else {
                        expr_code.appendFmt(".{{ .ok = {s} }}", .{raw_c.asSlice()})?;
                    }
                }
            },
            else => {},
        }
    }
    if (!handled_result) {
        if (vd.ty != NO_NODE) {
            if (t_lit := emitExprWithExpectedTuple(cg, init_id, vd.ty)?) {
                expr_code.appendSlice(t_lit.asSlice())?;
            } else if (fa_lit := emitExprWithExpectedFixedArray(cg, init_id, vd.ty)?) {
                expr_code.appendSlice(fa_lit.asSlice())?;
            } else if (target_zig_ty := numericTargetZigTypeForIfLit(cg, vd.ty, init_id)?) {
                if (!tryEmitRuntimeIfWithNumericType(cg, init_id, target_zig_ty.asSlice(), &expr_code)?) {
                    const ec = emitExprToOwned(cg, init_id)?;
                    expr_code.appendSlice(ec.asSlice())?;
                }
            } else {
                const ec = emitExprToOwned(cg, init_id)?;
                expr_code.appendSlice(ec.asSlice())?;
            }
        } else {
            let emitted_num_if = false;
            switch (cg.pool.getExpr(init_id)) {
                .If => |if_id| {
                    const i = cg.pool.getIfExpr(if_id);
                    if (i.alt != NO_NODE && !i.is_comptime) {
                        if (is_float := isUntypedNumericLit(cg, init_id)) {
                            const tgt: []const u8 = if (is_float) "f64" else "i32";
                            emitted_num_if = tryEmitRuntimeIfWithNumericType(cg, init_id, tgt, &expr_code)?;
                        }
                    }
                },
                else => {},
            }
            if (!emitted_num_if) {
                const ec = emitExprToOwned(cg, init_id)?;
                expr_code.appendSlice(ec.asSlice())?;
            }
        }
    }
    cg.expected_box_trait = old_box_trait;
    cg.expected_array_elem_type = old_array_elem;
    cg.expected_fixed_array = old_fixed_array;

    const ec_s = expr_code.asSlice();
    const is_try = std.mem.startsWith(u8, ec_s, "try ");
    const final_expr = if (is_try) ec_s[4..] else ec_s;

    if (vd.pat == NO_NODE) return;
    switch (cg.pool.getPattern(vd.pat)) {
        .Wildcard => {
            emitDiscardVarInit(cg, init_id, ec_s)?;
            return;
        },
        .Ident => |ident| {
            const sym_buf = OwnedBytes.fromSlice(cg.alloc, cg.astIdentText(ident))?;
            const sym = sym_buf.asSlice();
            if (std.mem.eql(u8, sym, "_")) {
                emitDiscardVarInit(cg, init_id, ec_s)?;
                return;
            }
            emitIdentVarDecl(cg, vd_id, ident, sym, init_id, final_expr, is_try, binfo.sources.len > 0, binfo.is_ref_struct)?;
        },
        .Tuple => |elems_r| {
            emitTupleVarDecl(cg, vd_id, elems_r, init_id, final_expr, is_try)?;
        },
        .Object => |props_r| {
            emitObjectVarDecl(cg, vd_id, props_r, init_id, final_expr, is_try)?;
        },
        else => {},
    }
}

fn emitDiscardVarInit(cg: *Codegen, init_id: ExprId, ec_s: []const u8): RaiiColError!void {
    let line = OwnedBytes.init(cg.alloc);
    switch (cg.pool.getExpr(init_id)) {
        .Ident => |id| {
            const sym = cg.astIdentText(id);
            if (std.mem.eql(u8, sym, "_") || std.mem.eql(u8, sym, "this")) {
                if (cg.is_class_method) {
                    line.appendFmt("_ = {s};", .{ec_s})?;
                    cg.writeToCase(line.asSlice())?;
                } else if (std.mem.eql(u8, sym, "this")) {
                    line.appendFmt("_ = &{s};", .{ec_s})?;
                    cg.writeToCase(line.asSlice())?;
                }
                return;
            }
            line.appendFmt("_ = &{s};", .{ec_s})?;
            cg.writeToCase(line.asSlice())?;
            return;
        },
        else => {},
    }
    line.appendFmt("_ = {s};", .{ec_s})?;
    cg.writeToCase(line.asSlice())?;
}

fn emitIdentVarDecl(
    cg: *Codegen,
    vd_id: VarDeclId,
    ident: Ident,
    sym: []const u8,
    init_id: ExprId,
    final_expr: []const u8,
    is_try: bool,
    has_borrow_srcs: bool,
    is_ref_st: bool,
): RaiiColError!void {
    const vd = cg.pool.getVarDecl(vd_id);
    * = cg.moved_vars.remove(sym);
    cg.recordStdOrTestingAlias(sym, init_id)?;

    if (vd.kind == VarDeclKind.Const) {
        cg.markConstVar(sym)?;
        recordConstTypeAliasIfAny(cg, vd.span, ident, sym, init_id, vd.is_pub)?;
    } else {
        cg.clearConstVar(sym)?;
    }

    const is_explicit_type_ty = vd.ty != NO_NODE && switch (cg.pool.getType(vd.ty)) {
        .Ref => |tid| std.mem.eql(u8, cg.astIdentText(tid), "type"),
        else => false,
    };
    const is_member_init = init_id != NO_NODE && switch (cg.pool.getExpr(init_id)) {
        .Member => true,
        else => false,
    };
    const is_type_ident_name = sym.len > 0
        && sym[0] >= 'A' && sym[0] <= 'Z'
        && !isAllCapsConstIdent(sym);
    const is_type_ns = is_explicit_type_ty
        || (vd.ty == NO_NODE
            && (isTypeNamespaceExpr(cg, init_id)
                || (vd.kind == VarDeclKind.Const
                    && isTypeExpr(cg, init_id)
                    && (!is_member_init || is_type_ident_name))));
    if (is_type_ns) {
        cg.local_type_namespace_vars.put(sym, 1)?;
    } else {
        * = cg.local_type_namespace_vars.remove(sym);
    }

    const is_void_zmap = (vd.ty != NO_NODE && isVoidValueZigMapType(cg, vd.ty)?)
        || isVoidValueZigMapInit(cg, init_id);
    if (is_void_zmap) {
        cg.void_value_zig_maps.put(sym, 1)?;
    } else {
        * = cg.void_value_zig_maps.remove(sym);
    }

    cg.var_scope_depth.put(sym, cg.current_scope_depth)?;
    if (!cg.is_state_machine) {
        const zig_ty = inferZigType(cg, vd.ty, init_id)?;
        cg.setLocalZigType(sym, zig_ty.asSlice())?;
    }

    let resolved_val_ty: TypeId = NO_NODE;
    if (vd.ty != NO_NODE) {
        cg.setVarType(sym, vd.ty)?;
        resolved_val_ty = vd.ty;
    } else {
        const inf_ty = inferCpType(cg, init_id)?;
        if (inf_ty != NO_NODE) {
            cg.setVarType(sym, inf_ty)?;
            resolved_val_ty = inf_ty;
        }
    }

    let is_var_borrow = has_borrow_srcs;
    if (vd.ty != NO_NODE) {
        switch (cg.pool.getType(vd.ty)) {
            .BorrowType => { is_var_borrow = true; },
            else => {},
        }
    }
    if (vd.kind == VarDeclKind.Let && has_borrow_srcs && isCopyStructOrEnum(cg, resolved_val_ty)) {
        is_var_borrow = false;
    }

    const is_raw_or_borrow_ty = isRawPtrOrBorrowType(cg, resolved_val_ty);
    const is_explicit_move = switch (cg.pool.getExpr(init_id)) {
        .Move => true,
        else => false,
    };
    const is_field_or_elem_read = switch (cg.pool.getExpr(init_id)) {
        .Member, .Index, .Deref => true,
        else => false,
    };
    const is_plain_ident_read = switch (cg.pool.getExpr(init_id)) {
        .Ident => true,
        else => false,
    };
    if (is_explicit_move) {
        is_var_borrow = false;
    } else if (is_field_or_elem_read || isNonOwningContainerAccessorExpr(cg, init_id)?) {
        is_var_borrow = true;
    } else if (is_plain_ident_read && !is_raw_or_borrow_ty && !isCopyType(cg, resolved_val_ty)) {
        is_var_borrow = true;
    }

    if (is_ref_st) {
        cg.var_is_ref_struct.put(sym, 1)?;
    } else if (vd.ty != NO_NODE) {
        switch (cg.pool.getType(vd.ty)) {
            .Ref => |cid| {
                if (cg.ref_classes.contains(cg.astIdentText(cid))) {
                    cg.var_is_ref_struct.put(sym, 1)?;
                }
            },
            else => {},
        }
    }

    if (std.mem.eql(u8, final_expr, "undefined") && !cg.is_lib_mode) {
        const is_buf = vd.ty != NO_NODE && switch (cg.pool.getType(vd.ty)) {
            .FixedArray, .Array, .Ref, .Tuple => true,
            else => false,
        };
        if (!is_buf) {
            cg.uninitialized_vars.put(sym, 1)?;
        }
    }

    const skip_drop = is_var_borrow || is_raw_or_borrow_ty || is_field_or_elem_read || is_plain_ident_read;
    const needs_drop = !skip_drop && typeHasRelease(cg, resolved_val_ty);
    const needs_err_drop = !skip_drop && currentFnReturnsErrorUnion(cg)? && typeHasErrRelease(cg, resolved_val_ty);
    const needs_any_drop = needs_drop || needs_err_drop;
    const is_value_struct_drop = needs_any_drop && !isZigHeapPtrType(cg, resolved_val_ty);

    let is_type_builtin = false;
    switch (cg.pool.getExpr(init_id)) {
        .Builtin => |b| {
            const bn = cg.astStrText(b.name);
            is_type_builtin = std.mem.eql(u8, bn, "@typeOf") || std.mem.eql(u8, bn, "@TypeOf")
                || std.mem.eql(u8, bn, "@typeInfo") || std.mem.eql(u8, bn, "@TypeInfo");
        },
        else => {},
    }
    const is_const = vd.kind == VarDeclKind.Const || is_type_builtin;
    const emit_zig_const = is_const && !(is_value_struct_drop && !is_type_ns && !vd.is_comptime);

    let lhs = OwnedBytes.init(cg.alloc);
    if (cg.is_state_machine) {
        lhs.appendSlice("ctx.")?;
        appendEscapedZigIdent(&lhs, sym)?;
    } else {
        if (vd.is_threadlocal) {
            lhs.appendSlice("threadlocal var ")?;
        } else if (emit_zig_const) {
            lhs.appendSlice(if (vd.is_comptime) "comptime const " else "const ")?;
        } else {
            lhs.appendSlice(if (vd.is_comptime) "comptime var " else "var ")?;
        }
        const zig_name = cg.bindLocalZigName(sym)?;
        lhs.appendSlice(zig_name.asSlice())?;
        appendVarTypeAnnot(cg, vd_id, init_id, final_expr, &lhs)?;
    }

    let init_val = OwnedBytes.init(cg.alloc);
    const is_cstr_mut = vd.ty != NO_NODE && vd.kind != VarDeclKind.Const
        && switch (cg.pool.getType(vd.ty)) { .CStr => true, else => false }
        && ((final_expr.len > 0 && final_expr[0] == '"')
            || switch (cg.pool.getExpr(init_id)) {
                .Lit => |l| switch (l) { .Str => true, else => false },
                else => false,
            });
    const is_raw_ptr_borrow = vd.ty != NO_NODE
        && switch (cg.pool.getType(vd.ty)) { .ManyRawPtr, .CPtr => true, else => false }
        && switch (cg.pool.getExpr(init_id)) { .Borrow => true, else => false };
    const is_slice_arr_lit = vd.ty != NO_NODE
        && isSliceTypeNode(cg, vd.ty)
        && switch (cg.pool.getExpr(init_id)) { .Array => true, else => false }
        && std.mem.startsWith(u8, final_expr, ".{");

    if (is_cstr_mut) {
        init_val.appendFmt("@constCast({s})", .{final_expr})?;
    } else if (is_raw_ptr_borrow) {
        init_val.appendFmt("@ptrCast({s})", .{final_expr})?;
    } else if (is_slice_arr_lit) {
        init_val.appendFmt("&{s}", .{final_expr})?;
    } else {
        init_val.appendSlice(final_expr)?;
    }

    let decl_line = OwnedBytes.init(cg.alloc);
    if (is_try) {
        decl_line.appendFmt("{s} = try {s};", .{ lhs.asSlice(), init_val.asSlice() })?;
    } else {
        decl_line.appendFmt("{s} = {s};", .{ lhs.asSlice(), init_val.asSlice() })?;
    }
    cg.writeToCase(decl_line.asSlice())?;

    // If initializing from a moved local RAII variable, disarm the source's drop flag!
    if (!cg.is_state_machine && !is_var_borrow) {
        if (src_sym := extractRaiiMoveSource(cg, init_id)) {
            const src_is_borrow = cg.mut_borrow_loop_vars.contains(src_sym)
                || (cg.current_fn_params.contains(src_sym) && !cg.move_fn_params.contains(src_sym));
            if (!std.mem.eql(u8, src_sym, sym) && !src_is_borrow) {
                emitMoveDropFlag(cg, src_sym)?;
            }
        }
    }

    if (!cg.is_state_machine && !is_var_borrow && needs_any_drop) {
        const zig_var_name = cg.resolveLocalZigName(sym)?;
        if (!emit_zig_const) {
            let use_line = OwnedBytes.init(cg.alloc);
            use_line.appendFmt("_ = &{s};", .{zig_var_name.asSlice()})?;
            cg.writeToCase(use_line.asSlice())?;
        }
        emitVarRaiiDeferImpl(cg, sym, resolved_val_ty)?;
    } else if (!cg.is_state_machine) {
        * = cg.drop_flag_vars.remove(sym);
        const zig_var_name = cg.resolveLocalZigName(sym)?;
        if (!emit_zig_const) {
            let use_line = OwnedBytes.init(cg.alloc);
            use_line.appendFmt("_ = &{s};", .{zig_var_name.asSlice()})?;
            cg.writeToCase(use_line.asSlice())?;
        } else if (cg.std_aliases.contains(sym) || cg.testing_aliases.contains(sym)) {
            let use_line = OwnedBytes.init(cg.alloc);
            use_line.appendFmt("_ = {s};", .{zig_var_name.asSlice()})?;
            cg.writeToCase(use_line.asSlice())?;
        } else if (!is_type_ns && !vd.is_comptime) {
            const is_used = if (cg.fast_borrow_path)
                cg.fast_used_idents.contains(sym)
            else
                cg.last_use_map.contains(sym);
            if (!is_used) {
                let use_line = OwnedBytes.init(cg.alloc);
                use_line.appendFmt("_ = &{s};", .{zig_var_name.asSlice()})?;
                cg.writeToCase(use_line.asSlice())?;
            }
        }
    }
}

fn isSliceTypeNode(cg: *Codegen, ty_id: TypeId): bool {
    if (ty_id == NO_NODE) return false;
    switch (cg.pool.getType(ty_id)) {
        .Array, .SentinelSlice => return true,
        .BorrowType => |bt| {
            return bt.inner != NO_NODE && switch (cg.pool.getType(bt.inner)) {
                .Array => true,
                else => false,
            };
        },
        else => return false,
    }
}

fn appendVarTypeAnnot(
    cg: *Codegen,
    vd_id: VarDeclId,
    init_id: ExprId,
    final_expr: []const u8,
    out: *OwnedBytes,
): RaiiColError!void {
    const vd = cg.pool.getVarDecl(vd_id);
    if (std.mem.eql(u8, final_expr, "undefined")) {
        if (vd.ty != NO_NODE) {
            out.appendSlice(": ")?;
            mapTypeToZig(cg, vd.ty, out)?;
        }
        return;
    }
    if (vd.ty != NO_NODE) {
        switch (cg.pool.getType(vd.ty)) {
            .Ref => |id| {
                if (cg.trait_defs.contains(cg.astIdentText(id))) return;
            },
            .BorrowType => |bt| {
                if (bt.inner != NO_NODE) {
                    switch (cg.pool.getType(bt.inner)) {
                        .Array => |elem| {
                            out.appendSlice(if (bt.is_mut) ": []" else ": []const ")?;
                            mapTypeToZig(cg, elem, out)?;
                            return;
                        },
                        .String => {
                            out.appendSlice(if (bt.is_mut) ": []u8" else ": []const u8")?;
                            return;
                        },
                        else => {},
                    }
                }
            },
            .CStr => {
                out.appendSlice(if (vd.kind == VarDeclKind.Const) ": [*:0]const u8" else ": [*:0]u8")?;
                return;
            },
            else => {},
        }
        out.appendSlice(": ")?;
        mapTypeToZig(cg, vd.ty, out)?;
        return;
    }
    switch (cg.pool.getExpr(init_id)) {
        .Lit => |l| {
            switch (l) {
                .Int => out.appendSlice(": i32")?,
                .Float => out.appendSlice(": f32")?,
                .Str => out.appendSlice(": []const u8")?,
                else => {},
            }
        },
        .Array => {
            const inf = inferCpType(cg, init_id)?;
            if (inf != NO_NODE) {
                if (vd.kind == VarDeclKind.Const && std.mem.startsWith(u8, final_expr, "cp_array_lit(")) {
                    switch (cg.pool.getType(inf)) {
                        .Array => |elem| {
                            out.appendSlice(": []const ")?;
                            mapTypeToZig(cg, elem, out)?;
                            return;
                        },
                        else => {},
                    }
                }
                out.appendSlice(": ")?;
                mapTypeToZig(cg, inf, out)?;
            }
        },
        .Object => {
            const inf = inferCpType(cg, init_id)?;
            if (inf != NO_NODE) {
                out.appendSlice(": ")?;
                mapTypeToZig(cg, inf, out)?;
            }
        },
        .While => {
            const inf = inferCpType(cg, init_id)?;
            if (inf != NO_NODE) {
                switch (cg.pool.getType(inf)) {
                    .I32 => out.appendSlice(": i32")?,
                    .F32 => out.appendSlice(": f32")?,
                    else => {},
                }
            }
        },
        else => {},
    }
}

fn recordConstTypeAliasIfAny(
    cg: *Codegen,
    span: Span,
    ident: Ident,
    sym: []const u8,
    init_id: ExprId,
    is_pub: bool,
): RaiiColError!void {
    switch (cg.pool.getExpr(init_id)) {
        .TypeVal => |tv| {
            const ta_id = cg.pool.pushTypeAlias(TypeAliasDecl{
                span: span,
                ident: ident,
                target_ty: tv.target_ty,
                is_pub: is_pub,
            })?;
            cg.type_aliases.put(sym, ta_id)?;
        },
        .Ident => |cid| {
            const csym = cg.astIdentText(cid);
            if (cg.class_defs.contains(csym) || cg.type_aliases.contains(csym) || cg.enum_defs.contains(csym)) {
                const ref_ty = cg.pool.pushType(TypeNode{ Ref: cid })?;
                const ta_id = cg.pool.pushTypeAlias(TypeAliasDecl{
                    span: span,
                    ident: ident,
                    target_ty: ref_ty,
                    is_pub: is_pub,
                })?;
                cg.type_aliases.put(sym, ta_id)?;
            }
        },
        .Member => |mid| {
            const prop = cg.pool.getMemberExpr(mid).prop;
            const psym = cg.astIdentText(prop);
            if (cg.class_defs.contains(psym) || cg.type_aliases.contains(psym) || cg.enum_defs.contains(psym)) {
                const ref_ty = cg.pool.pushType(TypeNode{ Ref: prop })?;
                const ta_id = cg.pool.pushTypeAlias(TypeAliasDecl{
                    span: span,
                    ident: ident,
                    target_ty: ref_ty,
                    is_pub: is_pub,
                })?;
                cg.type_aliases.put(sym, ta_id)?;
            }
        },
        else => {},
    }
}

// ============================================================================
// Tuple & Object Destructuring Variable Declarations
// ============================================================================

fn emitTupleVarDecl(
    cg: *Codegen,
    vd_id: VarDeclId,
    elems_r: IdRange,
    init_id: ExprId,
    final_expr: []const u8,
    is_try: bool,
): RaiiColError!void {
    const vd = cg.pool.getVarDecl(vd_id);
    const tmp_id = cg.nextTmp();
    let tmp_line = OwnedBytes.init(cg.alloc);
    if (is_try) {
        tmp_line.appendFmt("const _tmp_v{d} = try {s};", .{ tmp_id, final_expr })?;
    } else {
        tmp_line.appendFmt("const _tmp_v{d} = {s};", .{ tmp_id, final_expr })?;
    }
    cg.writeToCase(tmp_line.asSlice())?;

    let init_ty = inferCpType(cg, init_id)?;
    while (init_ty != NO_NODE) {
        switch (cg.pool.getType(init_ty)) {
            .BorrowType => |bt| { init_ty = bt.inner; },
            else => break,
        }
    }

    const elem_ids = cg.pool.getIdSlice(elems_r);
    let has_rest = false;
    let rest_pos: usize = 0;
    let ri: usize = 0;
    while (ri < elem_ids.len) : (ri += 1) {
        switch (cg.pool.getPattern(elem_ids[ri])) {
            .Rest => {
                has_rest = true;
                rest_pos = ri;
                break;
            },
            else => {},
        }
    }
    const kw: []const u8 = if (vd.kind == VarDeclKind.Const) "const" else "var";

    let idx: usize = 0;
    while (idx < elem_ids.len) : (idx += 1) {
        switch (cg.pool.getPattern(elem_ids[idx])) {
            .Ident => |ident| {
                const sym_buf = OwnedBytes.fromSlice(cg.alloc, cg.astIdentText(ident))?;
                const sym = sym_buf.asSlice();
                cg.var_scope_depth.put(sym, cg.current_scope_depth)?;
                if (!cg.is_state_machine && !cg.locals.contains(sym)) {
                    cg.setLocalZigType(sym, "anytype")?;
                }
                bindTupleElemType(cg, sym, init_ty, idx, elem_ids.len, has_rest, rest_pos)?;
                let line = OwnedBytes.init(cg.alloc);
                if (cg.is_state_machine) {
                    line.appendSlice("ctx.")?;
                    appendEscapedZigIdent(&line, sym)?;
                } else {
                    const zn = cg.bindLocalZigName(sym)?;
                    line.appendFmt("{s} {s}", .{ kw, zn.asSlice() })?;
                }
                if (has_rest && idx > rest_pos) {
                    const offset_from_end = elem_ids.len - idx;
                    line.appendFmt(" = cp_unpack_tail(_tmp_v{d}, {d});", .{ tmp_id, offset_from_end })?;
                } else {
                    line.appendFmt(" = cp_unpack_elem(_tmp_v{d}, {d});", .{ tmp_id, idx })?;
                }
                cg.writeToCase(line.asSlice())?;
                if (!cg.is_state_machine) {
                    const zn = cg.resolveLocalZigName(sym)?;
                    let ul = OwnedBytes.init(cg.alloc);
                    ul.appendFmt("_ = &{s};", .{zn.asSlice()})?;
                    cg.writeToCase(ul.asSlice())?;
                }
            },
            .Rest => |inner_pat| {
                if (inner_pat != NO_NODE) {
                    switch (cg.pool.getPattern(inner_pat)) {
                        .Ident => |ident| {
                            const sym_buf = OwnedBytes.fromSlice(cg.alloc, cg.astIdentText(ident))?;
                            const sym = sym_buf.asSlice();
                            cg.var_scope_depth.put(sym, cg.current_scope_depth)?;
                            if (!cg.is_state_machine && !cg.locals.contains(sym)) {
                                cg.setLocalZigType(sym, "anytype")?;
                            }
                            const suffix_len = elem_ids.len - 1 - idx;
                            let line = OwnedBytes.init(cg.alloc);
                            if (cg.is_state_machine) {
                                line.appendSlice("ctx.")?;
                                appendEscapedZigIdent(&line, sym)?;
                            } else {
                                const zn = cg.bindLocalZigName(sym)?;
                                line.appendFmt("{s} {s}", .{ kw, zn.asSlice() })?;
                            }
                            line.appendFmt(" = cp_unpack_slice(_tmp_v{d}, {d}, {d});", .{ tmp_id, idx, suffix_len })?;
                            cg.writeToCase(line.asSlice())?;
                            if (!cg.is_state_machine) {
                                const zn = cg.resolveLocalZigName(sym)?;
                                let ul = OwnedBytes.init(cg.alloc);
                                ul.appendFmt("_ = &{s};", .{zn.asSlice()})?;
                                cg.writeToCase(ul.asSlice())?;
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

fn bindTupleElemType(
    cg: *Codegen,
    sym: []const u8,
    init_ty: TypeId,
    idx: usize,
    total_elems: usize,
    has_rest: bool,
    rest_pos: usize,
): RaiiColError!void {
    if (init_ty == NO_NODE) return;
    switch (cg.pool.getType(init_ty)) {
        .Array => |elem_ty| cg.setVarType(sym, elem_ty)?,
        .Tuple => |tys_r| {
            const tys = cg.pool.getIdSlice(tys_r);
            if (!has_rest || idx < rest_pos) {
                if (idx < tys.len) cg.setVarType(sym, tys[idx])?;
            } else {
                const offset = total_elems - idx;
                if (tys.len >= offset) cg.setVarType(sym, tys[tys.len - offset])?;
            }
        },
        .Object => |fids_r| {
            const fids = cg.pool.getIdSlice(fids_r);
            if (!has_rest || idx < rest_pos) {
                if (idx < fids.len) cg.setVarType(sym, cg.pool.getField(fids[idx]).ty)?;
            } else {
                const offset = total_elems - idx;
                if (fids.len >= offset) cg.setVarType(sym, cg.pool.getField(fids[fids.len - offset]).ty)?;
            }
        },
        else => {},
    }
}

fn emitObjectVarDecl(
    cg: *Codegen,
    vd_id: VarDeclId,
    props_r: IdRange,
    init_id: ExprId,
    final_expr: []const u8,
    is_try: bool,
): RaiiColError!void {
    const vd = cg.pool.getVarDecl(vd_id);
    const prop_ids = cg.pool.getIdSlice(props_r);
    let whole_mode = DestructureMode.ReadOnly;
    let base_expr = init_id;
    switch (cg.pool.getExpr(init_id)) {
        .Move => |inner| {
            whole_mode = DestructureMode.Move;
            base_expr = inner;
        },
        .Borrow => |b| {
            whole_mode = if (b.is_mut) DestructureMode.MutBorrow else DestructureMode.ReadOnly;
            base_expr = b.expr;
        },
        else => {},
    }

    let any_mut_prop = false;
    let pi: usize = 0;
    while (pi < prop_ids.len) : (pi += 1) {
        if (cg.pool.getObjectPatProp(prop_ids[pi]).mode == DestructureMode.MutBorrow) {
            any_mut_prop = true;
            break;
        }
    }
    let init_ty = inferCpType(cg, base_expr)?;
    let base_already_ptr = false;
    if (init_ty != NO_NODE) {
        base_already_ptr = isZigHeapPtrType(cg, init_ty) || isRawPtrOrBorrowType(cg, init_ty);
    }
    while (init_ty != NO_NODE) {
        switch (cg.pool.getType(init_ty)) {
            .BorrowType => |bt| { init_ty = bt.inner; },
            else => break,
        }
    }

    const tmp_id = cg.nextTmp();
    let tmp_line = OwnedBytes.init(cg.alloc);
    if (is_try) {
        tmp_line.appendFmt("const _tmp_obj{d} = try {s};", .{ tmp_id, final_expr })?;
    } else if (any_mut_prop && whole_mode != DestructureMode.MutBorrow && !base_already_ptr) {
        tmp_line.appendFmt("const _tmp_obj{d} = (&{s});", .{ tmp_id, final_expr })?;
    } else {
        tmp_line.appendFmt("const _tmp_obj{d} = {s};", .{ tmp_id, final_expr })?;
    }
    cg.writeToCase(tmp_line.asSlice())?;

    const kw: []const u8 = if (vd.kind == VarDeclKind.Const) "const" else "var";
    let idx: usize = 0;
    while (idx < prop_ids.len) : (idx += 1) {
        const prop = cg.pool.getObjectPatProp(prop_ids[idx]);
        const key_name_buf = OwnedBytes.fromSlice(cg.alloc, cg.astIdentText(prop.key))?;
        const key_name = key_name_buf.asSlice();
        if (prop.is_rest) continue;
        if (prop.val != NO_NODE) {
            const is_wc = switch (cg.pool.getPattern(prop.val)) {
                .Wildcard => true,
                else => false,
            };
            if (is_wc) continue;
        }
        let bound_name_buf = OwnedBytes.fromSlice(cg.alloc, key_name)?;
        if (prop.val != NO_NODE) {
            switch (cg.pool.getPattern(prop.val)) {
                .Ident => |id| {
                    bound_name_buf.clear();
                    bound_name_buf.appendSlice(cg.astIdentText(id))?;
                },
                else => {},
            }
        }
        const bound_name = bound_name_buf.asSlice();
        const eff_mode = if (prop.mode != DestructureMode.ReadOnly) prop.mode else whole_mode;
        const field_ty = lookupObjectFieldTy(cg, init_ty, key_name);

        cg.var_scope_depth.put(bound_name, cg.current_scope_depth)?;
        if (!cg.is_state_machine && !cg.locals.contains(bound_name)) {
            cg.setLocalZigType(bound_name, "anytype")?;
        }
        if (vd.kind == VarDeclKind.Const) {
            cg.markConstVar(bound_name)?;
        } else {
            cg.clearConstVar(bound_name)?;
        }
        if (field_ty != NO_NODE) {
            cg.setVarType(bound_name, field_ty)?;
        }

        let line = OwnedBytes.init(cg.alloc);
        const prop_needs_drop = eff_mode == DestructureMode.Move && typeHasRelease(cg, field_ty);
        const prop_needs_err = eff_mode == DestructureMode.Move && currentFnReturnsErrorUnion(cg)? && typeHasErrRelease(cg, field_ty);
        const prop_val_struct_drop = (prop_needs_drop || prop_needs_err) && !isZigHeapPtrType(cg, field_ty);
        if (cg.is_state_machine) {
            line.appendSlice("ctx.")?;
            appendEscapedZigIdent(&line, bound_name)?;
        } else {
            const eff_kw: []const u8 = if (vd.kind == VarDeclKind.Const && !prop_val_struct_drop) kw else "var";
            const zn = cg.bindLocalZigName(bound_name)?;
            line.appendFmt("{s} {s}", .{ eff_kw, zn.asSlice() })?;
        }
        if (eff_mode == DestructureMode.MutBorrow && !isZigHeapPtrType(cg, field_ty)) {
            line.appendFmt(" = &_tmp_obj{d}.{s};", .{ tmp_id, key_name })?;
        } else {
            line.appendFmt(" = _tmp_obj{d}.{s};", .{ tmp_id, key_name })?;
        }
        cg.writeToCase(line.asSlice())?;

        if (!cg.is_state_machine) {
            const zn = cg.resolveLocalZigName(bound_name)?;
            let ul = OwnedBytes.init(cg.alloc);
            ul.appendFmt("_ = &{s};", .{zn.asSlice()})?;
            cg.writeToCase(ul.asSlice())?;
            if (eff_mode == DestructureMode.Move && (prop_needs_drop || prop_needs_err)) {
                emitVarRaiiDeferImpl(cg, bound_name, field_ty)?;
            }
        }
    }
}

fn lookupObjectFieldTy(cg: *Codegen, init_ty: TypeId, key: []const u8): TypeId {
    if (init_ty == NO_NODE) return NO_NODE;
    switch (cg.pool.getType(init_ty)) {
        .Object => |fids_r| {
            const fids = cg.pool.getIdSlice(fids_r);
            let i: usize = 0;
            while (i < fids.len) : (i += 1) {
                const f = cg.pool.getField(fids[i]);
                if (std.mem.eql(u8, cg.astIdentText(f.ident), key)) return f.ty;
            }
            return NO_NODE;
        },
        .Ref => |cname| {
            if (cid := cg.class_defs.get(cg.astIdentText(cname))) {
                const fids = cg.pool.getIdSlice(cg.pool.getClass(cid).fields);
                let i: usize = 0;
                while (i < fids.len) : (i += 1) {
                    const f = cg.pool.getField(fids[i]);
                    if (std.mem.eql(u8, cg.astIdentText(f.ident), key)) return f.ty;
                }
            }
            return NO_NODE;
        },
        else => return NO_NODE,
    }
}
