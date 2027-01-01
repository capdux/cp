// cpc_cp/src/codegen/types_infer.cp
// 1:1 lossless port of `cpc/src/codegen/types/infer_cp.rs` (`inferExprType`,
// `inferCpType`, `inferCpTypeWithMock`, `isVectorExpr`, and re-exported `resolveThisType`).

import std from "std";
import {
    OwnedBytes, ManagedVec, ManagedStringMap, RaiiColError,
} from "cap:col";
import { Span, NO_NODE } from "../span.cp";
import {
    IdRange, Field, BlockStmt,
    TypeId, TypeNode, ArraySize, FixedArrayType,
    TypePair, BorrowTypeNode, RawPtrType,
    ExprId, BinaryOp,
} from "../ast.cp";
import { isZigArbitraryIntTypeName } from "./zig_escape.cp";
import { Codegen } from "./state.cp";
import {
    unwrapOptional, resolveTypeAliasDeep, resolveTypeAliasSym,
    errorTypeToCpType, isVectorType, typeFromNameStatic,
    lookupMethod, resolveVarTypeName, typeToDisplayString,
} from "./types_map.cp";
import {
    cloneMockMap, splitBaseName, mkRefType, isIntTypeId, isPrimCastType,
    unwrapBorrowSharedPtr, unwrapBorrowOnly, lookupClassFieldType,
    lookupReflectMemberType, resolveThisType as resolveThisTypeImpl,
    resolveOverloadedFnSig, upsertFieldId, findBreakVal, inferSyncPrimitiveCall,
} from "./types_infer_helper.cp";

pub fn resolveThisType(cg: *Codegen, ty_id: TypeId, concrete: []const u8): RaiiColError!TypeId {
    return resolveThisTypeImpl(cg, ty_id, concrete);
}

pub fn isVectorExpr(cg: *Codegen, expr_id: ExprId): RaiiColError!bool {
    if (expr_id == NO_NODE) return false;
    switch (cg.pool.getExpr(expr_id)) {
        .Ident => |id| {
            const sym = cg.astIdentText(id);
            const t = cg.getVarType(sym);
            if (t != NO_NODE && isVectorType(cg, t)) return true;
            if (z := cg.getLocalZigType(sym)) {
                if (std.mem.startsWith(u8, z, "@Vector(")) return true;
            }
            return false;
        },
        .Builtin => |call| {
            const bname = cg.astStrText(call.name);
            if (std.mem.eql(u8, bname, "@splat")
                || std.mem.eql(u8, bname, "@shuffle")
                || std.mem.eql(u8, bname, "@select")
                || std.mem.eql(u8, bname, "@Vector"))
            {
                return true;
            }
            const aids = cg.pool.getIdSlice(call.args);
            if (std.mem.eql(u8, bname, "@as") && aids.len > 0) {
                switch (cg.pool.getExpr(aids[0])) {
                    .Builtin => |inner| return std.mem.eql(u8, cg.astStrText(inner.name), "@Vector"),
                    .TypeVal => |tv| return isVectorType(cg, tv.target_ty),
                    .Ident => |id| {
                        const tmp = cg.pool.pushType(TypeNode{ Ref: id })?;
                        return isVectorType(cg, tmp);
                    },
                    else => {},
                }
            }
            return false;
        },
        .Cast => |c| return isVectorType(cg, c.target_ty),
        .Bin => |b| {
            switch (b.op) {
                .Add, .Sub, .Mul, .Div, .Mod,
                .BitAnd, .BitOr, .BitXor, .Shl, .Shr,
                .WrappingAdd, .WrappingSub, .WrappingMul,
                .SaturatingAdd, .SaturatingSub, .SaturatingMul, .SaturatingShl,
                .Eq, .NotEq, .Lt, .Gt, .LtEq, .GtEq => {
                    return isVectorExpr(cg, b.left)? || isVectorExpr(cg, b.right)?;
                },
                else => return false,
            }
        },
        .BitNot => |inner| return isVectorExpr(cg, inner),
        .Neg => |inner| return isVectorExpr(cg, inner),
        .If => |ifid| {
            const i = cg.pool.getIfExpr(ifid);
            if (isVectorExpr(cg, i.cons)?) return true;
            if (i.alt != NO_NODE) return isVectorExpr(cg, i.alt);
            return false;
        },
        else => {
            const t = inferCpType(cg, expr_id)?;
            return t != NO_NODE && isVectorType(cg, t);
        },
    }
}

// ============================================================================
// Primary CP Expression Type Inference (`inferExprType` / `inferCpType`)
// ============================================================================

/// Primary CP AST expression type inference entry point (alias of `inferCpType`).
pub fn inferExprType(cg: *Codegen, expr_id: ExprId): RaiiColError!TypeId {
    return inferCpType(cg, expr_id);
}

pub fn inferCpType(cg: *Codegen, expr_id: ExprId): RaiiColError!TypeId {
    let empty_mock = ManagedStringMap<TypeId>.init(cg.alloc);
    return inferCpTypeWithMock(cg, expr_id, &empty_mock);
}

pub fn inferCpTypeWithMock(
    cg: *Codegen,
    expr_id: ExprId,
    mock_types: *ManagedStringMap<TypeId>,
): RaiiColError!TypeId {
    if (expr_id == NO_NODE) return NO_NODE;
    switch (cg.pool.getExpr(expr_id)) {
        .Lit => |l| {
            switch (l) {
                .Int => return cg.pool.pushType(TypeNode.I32),
                .Float => return cg.pool.pushType(TypeNode.F32),
                .Str => return cg.pool.pushType(TypeNode.String),
                .Bool => return cg.pool.pushType(TypeNode.Bool),
                else => return NO_NODE,
            }
        },
        .Template => return cg.pool.pushType(TypeNode.String),
        .Ident => |id| {
            const sym = cg.astIdentText(id);
            if (mt := mock_types.get(sym)) return mt;
            if (std.mem.eql(u8, sym, "@build_profile")) return cg.pool.pushType(TypeNode.String);
            if (std.mem.eql(u8, sym, "Managed")) return mkRefType(cg, id.span, "Managed");
            if (std.mem.eql(u8, sym, "true") || std.mem.eql(u8, sym, "false")) {
                return cg.pool.pushType(TypeNode.Bool);
            }
            if (std.mem.eql(u8, sym, "this")
                || std.mem.eql(u8, sym, "_")
                || std.mem.eql(u8, sym, "self"))
            {
                if (!cg.current_class_name.isEmpty()) {
                    return mkRefType(cg, Span.empty(), cg.strSlice(cg.current_class_name));
                }
                return NO_NODE;
            }
            const vt = cg.getVarType(sym);
            if (vt != NO_NODE) {
                if (cg.narrowed_null_vars.contains(sym)) {
                    return unwrapOptional(cg, vt);
                }
                return vt;
            }
            if (!cg.current_class_name.isEmpty()) {
                return lookupClassFieldType(cg, cg.strSlice(cg.current_class_name), sym);
            }
            return NO_NODE;
        },
        .New => |nc| {
            if (nc.callee != NO_NODE) {
                switch (cg.pool.getExpr(nc.callee)) {
                    .Ident => |cid| return cg.pool.pushType(TypeNode{ Ref: cid }),
                    else => {},
                }
            }
            return NO_NODE;
        },
        .BoxNew => {
            if (!cg.expected_box_trait.isEmpty()) {
                const tr_id = cg.pool.makeIdent(Span.empty(), cg.strSlice(cg.expected_box_trait))?;
                return cg.pool.pushType(TypeNode{ BoxDyn: tr_id });
            }
            return NO_NODE;
        },
        .Downcast => |dcid| {
            const dc = cg.pool.getDowncastExpr(dcid);
            const ref_ty = cg.pool.pushType(TypeNode{ Ref: dc.target_ty })?;
            const brw = cg.pool.pushType(TypeNode{
                BorrowType: BorrowTypeNode{ inner: ref_ty, is_mut: dc.is_mut, lifetimes: IdRange.empty() },
            })?;
            return cg.pool.pushType(TypeNode{ Optional: brw });
        },
        .EnumInit => |eiid| {
            const ei = cg.pool.getEnumInit(eiid);
            return cg.pool.pushType(TypeNode{ Ref: ei.enum_name });
        },
        .Cast => |c| {
            if (c.target_ty != NO_NODE) {
                switch (cg.pool.getType(c.target_ty)) {
                    .RawPtr => |rp| {
                        const is_any = rp.inner != NO_NODE && switch (cg.pool.getType(rp.inner)) {
                            .Any => true,
                            else => false,
                        };
                        if (is_any && c.expr != NO_NODE) {
                            switch (cg.pool.getExpr(c.expr)) {
                                .Borrow => |b| {
                                    let base_ty = inferCpTypeWithMock(cg, b.expr, mock_types)?;
                                    if (base_ty != NO_NODE) {
                                        let step: usize = 1;
                                        while (step < rp.depth) : (step += 1) {
                                            switch (cg.pool.getType(base_ty)) {
                                                .RawPtr => |sub_rp| {
                                                    if (sub_rp.depth > 1) {
                                                        base_ty = cg.pool.pushType(TypeNode{
                                                            RawPtr: RawPtrType{ inner: sub_rp.inner, depth: sub_rp.depth - 1 },
                                                        })?;
                                                    } else {
                                                        base_ty = sub_rp.inner;
                                                    }
                                                },
                                                else => {},
                                            }
                                        }
                                        return cg.pool.pushType(TypeNode{
                                            RawPtr: RawPtrType{ inner: base_ty, depth: rp.depth },
                                        });
                                    }
                                },
                                else => {},
                            }
                        }
                    },
                    else => {},
                }
            }
            return c.target_ty;
        },
        .Deref => |inner| {
            const inner_ty = inferCpTypeWithMock(cg, inner, mock_types)?;
            if (inner_ty == NO_NODE) return NO_NODE;
            switch (cg.pool.getType(inner_ty)) {
                .RawPtr => |rp| {
                    if (rp.depth > 1) {
                        return cg.pool.pushType(TypeNode{
                            RawPtr: RawPtrType{ inner: rp.inner, depth: rp.depth - 1 },
                        });
                    }
                    return rp.inner;
                },
                .BorrowType => |bt| return bt.inner,
                else => return inner_ty,
            }
        },
        .BitNot => |inner| return inferCpTypeWithMock(cg, inner, mock_types),
        .Neg => |inner| return inferCpTypeWithMock(cg, inner, mock_types),
        .Move => |inner| return inferCpTypeWithMock(cg, inner, mock_types),
        .Await => |inner| return inferCpTypeWithMock(cg, inner, mock_types),
        .Borrow => |b| {
            const inner_ty = inferCpTypeWithMock(cg, b.expr, mock_types)?;
            if (inner_ty == NO_NODE) return NO_NODE;
            return cg.pool.pushType(TypeNode{
                BorrowType: BorrowTypeNode{ inner: inner_ty, is_mut: b.is_mut, lifetimes: IdRange.empty() },
            });
        },
        .Call => |c| return inferCallExprType(cg, c.callee, c.args, mock_types),
        .Member => |mid| return inferMemberExprType(cg, mid, mock_types),
        .OptMember => |mid| {
            const mem = cg.pool.getMemberExpr(mid);
            let cur = inferCpTypeWithMock(cg, mem.obj, mock_types)?;
            while (cur != NO_NODE) {
                switch (cg.pool.getType(cur)) {
                    .Optional => |inner| { cur = inner; },
                    .BorrowType => |bt| { cur = bt.inner; },
                    else => break,
                }
            }
            if (cur != NO_NODE) {
                switch (cg.pool.getType(cur)) {
                    .Ref => |cid| {
                        const fty = lookupClassFieldType(cg, cg.astIdentText(cid), cg.astIdentText(mem.prop));
                        if (fty != NO_NODE) {
                            switch (cg.pool.getType(fty)) {
                                .Optional => return fty,
                                else => return cg.pool.pushType(TypeNode{ Optional: fty }),
                            }
                        }
                    },
                    else => {},
                }
            }
            return NO_NODE;
        },
        .OptCall => |call| {
            if (call.callee != NO_NODE) {
                let mem_id: u32 = NO_NODE;
                switch (cg.pool.getExpr(call.callee)) {
                    .Member => |m| { mem_id = m; },
                    .OptMember => |m| { mem_id = m; },
                    else => {},
                }
                if (mem_id != NO_NODE) {
                    const mem = cg.pool.getMemberExpr(mem_id);
                    let cur = inferCpTypeWithMock(cg, mem.obj, mock_types)?;
                    while (cur != NO_NODE) {
                        switch (cg.pool.getType(cur)) {
                            .Optional => |inner| { cur = inner; },
                            .BorrowType => |bt| { cur = bt.inner; },
                            else => break,
                        }
                    }
                    if (cur != NO_NODE) {
                        let tname_opt: ([]const u8)? = null;
                        switch (cg.pool.getType(cur)) {
                            .Ref => |cid| { tname_opt = cg.astIdentText(cid); },
                            .BoxDyn => |cid| { tname_opt = cg.astIdentText(cid); },
                            else => {},
                        }
                        if (tname := tname_opt) {
                            const lm_opt = lookupMethod(cg, tname, cg.astIdentText(mem.prop))?;
                            if (lm := lm_opt) {
                                if (lm.ret_ty != NO_NODE) {
                                    switch (cg.pool.getType(lm.ret_ty)) {
                                        .Optional => return lm.ret_ty,
                                        else => return cg.pool.pushType(TypeNode{ Optional: lm.ret_ty }),
                                    }
                                }
                            }
                        }
                    }
                }
            }
            return NO_NODE;
        },
        .Question => |inner| {
            const inner_ty = inferCpTypeWithMock(cg, inner, mock_types)?;
            if (inner_ty == NO_NODE) return NO_NODE;
            const resolved = resolveTypeAliasDeep(cg, inner_ty);
            switch (cg.pool.getType(resolved)) {
                .ResultType => |rt| return rt.ok_ty,
                .ErrorUnion => |eu| return eu,
                .Optional => |opt| return opt,
                else => return resolved,
            }
        },
        .QuestionFallback => |qf| {
            const inner_ty = inferCpTypeWithMock(cg, qf.expr, mock_types)?;
            if (inner_ty != NO_NODE) {
                const resolved = resolveTypeAliasDeep(cg, inner_ty);
                let ok_ty = resolved;
                switch (cg.pool.getType(resolved)) {
                    .ResultType => |rt| { ok_ty = resolveTypeAliasDeep(cg, rt.ok_ty); },
                    .ErrorUnion => |eu| { ok_ty = resolveTypeAliasDeep(cg, eu); },
                    .Optional => |opt| return opt,
                    else => return resolved,
                }
                if (ok_ty != NO_NODE) {
                    switch (cg.pool.getType(ok_ty)) {
                        .Optional => |opt| return opt,
                        else => return ok_ty,
                    }
                }
            }
            if (!qf.is_return_fallback) {
                return inferCpTypeWithMock(cg, qf.fallback, mock_types);
            }
            return NO_NODE;
        },
        .NullCoalesce => |nc| {
            const l_ty = inferCpTypeWithMock(cg, nc.left, mock_types)?;
            if (l_ty != NO_NODE) {
                const resolved = resolveTypeAliasDeep(cg, l_ty);
                switch (cg.pool.getType(resolved)) {
                    .Optional => |opt| return opt,
                    else => return l_ty,
                }
            }
            return inferCpTypeWithMock(cg, nc.right, mock_types);
        },
        .Catch => |cid| {
            const ce = cg.pool.getCatchExpr(cid);
            const inner_ty = inferCpTypeWithMock(cg, ce.expr, mock_types)?;
            if (inner_ty == NO_NODE) return NO_NODE;
            const resolved = resolveTypeAliasDeep(cg, inner_ty);
            switch (cg.pool.getType(resolved)) {
                .ResultType => |rt| return rt.ok_ty,
                .ErrorUnion => |eu| return eu,
                else => return inner_ty,
            }
        },
        .Bin => |b| return inferBinExprType(cg, b.span, b.op, b.left, b.right, mock_types),
        .Match => |mid| return inferMatchExprType(cg, mid, mock_types),
        .Object => |fields| return inferObjectExprType(cg, fields, mock_types),
        .Array => |items| {
            const ids = cg.pool.getIdSlice(items);
            if (ids.len > 0) {
                const elem_ty = inferCpTypeWithMock(cg, ids[0], mock_types)?;
                if (elem_ty != NO_NODE) {
                    return cg.pool.pushType(TypeNode{ Array: elem_ty });
                }
            }
            return NO_NODE;
        },
        .ArrayRepeat => |ar| {
            let val_ty = inferCpTypeWithMock(cg, ar.val, mock_types)?;
            if (val_ty == NO_NODE) val_ty = cg.pool.pushType(TypeNode.U8)?;
            if (ar.count != NO_NODE) {
                switch (cg.pool.getExpr(ar.count)) {
                    .Lit => |l| {
                        switch (l) {
                            .Int => |n| {
                                return cg.pool.pushType(TypeNode{
                                    FixedArray: FixedArrayType{
                                        elem: val_ty,
                                        size: ArraySize{ Literal: n as usize },
                                    },
                                });
                            },
                            else => {},
                        }
                    },
                    .Ident => |id| {
                        return cg.pool.pushType(TypeNode{
                            FixedArray: FixedArrayType{
                                elem: val_ty,
                                size: ArraySize{ Ident: id },
                            },
                        });
                    },
                    else => {},
                }
            }
            return cg.pool.pushType(TypeNode{ Array: val_ty });
        },
        .Slice => |s| {
            const obj_ty = inferCpTypeWithMock(cg, s.obj, mock_types)?;
            if (obj_ty == NO_NODE) return NO_NODE;
            switch (cg.pool.getType(obj_ty)) {
                .ManyRawPtr => |elem| return cg.pool.pushType(TypeNode{ Array: elem }),
                .FixedArray => |fa| return cg.pool.pushType(TypeNode{ Array: fa.elem }),
                .CStr => return cg.pool.pushType(TypeNode.String),
                .Ref => |id| {
                    const sym = cg.astIdentText(id);
                    if (std.mem.eql(u8, sym, "cstring") || std.mem.eql(u8, sym, "cstr")) {
                        const u8_ty = cg.pool.pushType(TypeNode.U8)?;
                        return cg.pool.pushType(TypeNode{ Array: u8_ty });
                    }
                    return obj_ty;
                },
                else => return obj_ty,
            }
        },
        .Dict => return mkRefType(cg, Span.empty(), "Dict"),
        .ComptimeMap => |cm| {
            let val_ty = cm.target_ty;
            if (val_ty == NO_NODE) {
                const eids = cg.pool.getIdSlice(cm.entries);
                if (eids.len > 0) {
                    val_ty = inferCpTypeWithMock(cg, cg.pool.getObjectField(eids[0]).val, mock_types)?;
                }
                if (val_ty == NO_NODE) val_ty = cg.pool.pushType(TypeNode.Any)?;
            }
            const k_ty = cg.pool.pushType(TypeNode.String)?;
            return cg.pool.pushType(TypeNode{ Map: TypePair{ key: k_ty, val: val_ty } });
        },
        .InlineAsm => return cg.pool.pushType(TypeNode.Any),
        .Index => |idx| {
            const raw_ty = inferCpTypeWithMock(cg, idx.obj, mock_types)?;
            const obj_ty = unwrapBorrowOnly(cg, raw_ty);
            if (obj_ty == NO_NODE) return NO_NODE;
            switch (cg.pool.getType(obj_ty)) {
                .Dict => |tp| return cg.pool.pushType(TypeNode{ Optional: tp.val }),
                .Map => |tp| return cg.pool.pushType(TypeNode{ Optional: tp.val }),
                .Array => |inner| return inner,
                .FixedArray => |fa| return fa.elem,
                .String, .CStr => return cg.pool.pushType(TypeNode.U8),
                .ManyRawPtr => |inner| return inner,
                .CPtr => |inner| return inner,
                .Ref => |id| {
                    const sym = cg.astIdentText(id);
                    if (std.mem.eql(u8, sym, "cstring") || std.mem.eql(u8, sym, "cstr")) {
                        return cg.pool.pushType(TypeNode.U8);
                    }
                    if (std.mem.eql(u8, sym, "JsVal")) return obj_ty;
                    if (std.mem.eql(u8, sym, "Dict") || std.mem.eql(u8, sym, "Map")) {
                        const msg_ty = mkRefType(cg, Span.empty(), "Message")?;
                        return cg.pool.pushType(TypeNode{ Optional: msg_ty });
                    }
                    return NO_NODE;
                },
                else => return NO_NODE,
            }
        },
        .ReflectType, .ReflectOf => return mkRefType(cg, Span.empty(), "TypeInfo"),
        .TypeVal => return mkRefType(cg, Span.empty(), "type"),
        .Range => return cg.pool.pushType(TypeNode.I32),
        .ComptimeExpr => |e| return inferCpTypeWithMock(cg, e, mock_types),
        .Comptime => |b| return inferBlockExprType(cg, b, mock_types),
        .Unsafe => |b| return inferBlockExprType(cg, b, mock_types),
        .Arena => |b| return inferBlockExprType(cg, b, mock_types),
        .Unwrap => |inner| {
            const inner_ty = inferCpTypeWithMock(cg, inner, mock_types)?;
            if (inner_ty == NO_NODE) return NO_NODE;
            const resolved = resolveTypeAliasDeep(cg, inner_ty);
            switch (cg.pool.getType(resolved)) {
                .Optional => |u| return u,
                else => return inner_ty,
            }
        },
        .If => |ifid| {
            const i = cg.pool.getIfExpr(ifid);
            const t = inferCpTypeWithMock(cg, i.cons, mock_types)?;
            if (t != NO_NODE) return t;
            if (i.alt != NO_NODE) return inferCpTypeWithMock(cg, i.alt, mock_types);
            return NO_NODE;
        },
        .While => |we| {
            const ws = cg.pool.getWhileStmt(we.stmt);
            const bval = findBreakVal(cg, ws.body);
            if (bval != NO_NODE) {
                const t = inferCpTypeWithMock(cg, bval, mock_types)?;
                if (t != NO_NODE) return t;
            }
            if (we.else_expr != NO_NODE) return inferCpTypeWithMock(cg, we.else_expr, mock_types);
            return NO_NODE;
        },
        .Builtin => |call| {
            const bname = cg.astStrText(call.name);
            const aids = cg.pool.getIdSlice(call.args);
            if (std.mem.eql(u8, bname, "@as") && aids.len > 0) {
                switch (cg.pool.getExpr(aids[0])) {
                    .TypeVal => |tv| return tv.target_ty,
                    .Ident => |id| return cg.pool.pushType(TypeNode{ Ref: id }),
                    .Builtin => |inner| {
                        if (std.mem.eql(u8, cg.astStrText(inner.name), "@Vector")) {
                            return mkRefType(cg, call.span, "@Vector(...)");
                        }
                    },
                    else => {},
                }
            }
            if (std.mem.eql(u8, bname, "@select")) {
                if (aids.len > 2) {
                    const t = inferCpTypeWithMock(cg, aids[2], mock_types)?;
                    if (t != NO_NODE) return t;
                }
                if (aids.len > 3) {
                    const t = inferCpTypeWithMock(cg, aids[3], mock_types)?;
                    if (t != NO_NODE) return t;
                }
                return mkRefType(cg, call.span, "@Vector(...)");
            }
            if (std.mem.eql(u8, bname, "@shuffle")) {
                if (aids.len > 1) {
                    const t = inferCpTypeWithMock(cg, aids[1], mock_types)?;
                    if (t != NO_NODE) return t;
                }
                if (aids.len > 2) {
                    const t = inferCpTypeWithMock(cg, aids[2], mock_types)?;
                    if (t != NO_NODE) return t;
                }
                return mkRefType(cg, call.span, "@Vector(...)");
            }
            if (std.mem.eql(u8, bname, "@splat") || std.mem.eql(u8, bname, "@Vector")) {
                return mkRefType(cg, call.span, "@Vector(...)");
            }
            return NO_NODE;
        },
        else => return NO_NODE,
    }
}

// ============================================================================
// Call Expression Inference Helper
// ============================================================================

fn inferCallExprType(
    cg: *Codegen,
    callee_id: ExprId,
    args_range: IdRange,
    mock_types: *ManagedStringMap<TypeId>,
): RaiiColError!TypeId {
    const aids = cg.pool.getIdSlice(args_range);
    if (callee_id != NO_NODE) {
        switch (cg.pool.getExpr(callee_id)) {
            .Ident => |fid| {
                const sym = cg.astIdentText(fid);
                if (std.mem.eql(u8, sym, "join") || std.mem.eql(u8, sym, "@task_join")) {
                    let tys = ManagedVec<u32>.init(cg.alloc);
                    let i: usize = 0;
                    while (i < aids.len) : (i += 1) {
                        tys.push(cg.pool.pushType(TypeNode.String)?)?;
                    }
                    return cg.pool.pushType(TypeNode{ Tuple: cg.pool.pushIdList(tys.asSlice())? });
                }
                if (std.mem.eql(u8, sym, "spawn")
                    || std.mem.eql(u8, sym, "@task_spawn")
                    || std.mem.eql(u8, sym, "@task_spawn_cpu"))
                {
                    return mkRefType(cg, fid.span, "Task");
                }
                if (std.mem.eql(u8, sym, "next")) return cg.current_fn_ret_ty;
                if (std.mem.eql(u8, sym, "Error")) return mkRefType(cg, Span.empty(), "Error");
                if (std.mem.eql(u8, sym, "Mutex") || std.mem.eql(u8, sym, "RwLock")) {
                    if (aids.len == 0) return mkRefType(cg, fid.span, sym);
                    let inner = inferCpTypeWithMock(cg, aids[0], mock_types)?;
                    if (inner == NO_NODE) inner = cg.pool.pushType(TypeNode.I32)?;
                    let buf = OwnedBytes.init(cg.alloc);
                    buf.appendSlice(sym)?;
                    buf.appendByte('<')?;
                    typeToDisplayString(cg, inner, &buf)?;
                    buf.appendByte('>')?;
                    return mkRefType(cg, fid.span, buf.asSlice());
                }
                if (std.mem.eql(u8, sym, "Atomic")) {
                    let inner = if (aids.len > 0) inferCpTypeWithMock(cg, aids[0], mock_types)? else NO_NODE;
                    if (inner == NO_NODE) inner = cg.pool.pushType(TypeNode.I32)?;
                    let buf = OwnedBytes.init(cg.alloc);
                    buf.appendSlice("Atomic<")?;
                    typeToDisplayString(cg, inner, &buf)?;
                    buf.appendByte('>')?;
                    return mkRefType(cg, fid.span, buf.asSlice());
                }
                if (std.mem.eql(u8, sym, "Shared") && aids.len > 0) {
                    let inner = inferCpTypeWithMock(cg, aids[0], mock_types)?;
                    if (inner == NO_NODE) inner = cg.pool.pushType(TypeNode.I32)?;
                    return cg.pool.pushType(TypeNode{ Shared: inner });
                }
                if ((std.mem.eql(u8, sym, "string") || std.mem.eql(u8, sym, "String")) && aids.len == 1) {
                    return cg.pool.pushType(TypeNode.String);
                }
                if (std.mem.eql(u8, sym, "@alloc")) {
                    const u8_ty = cg.pool.pushType(TypeNode.U8)?;
                    return cg.pool.pushType(TypeNode{ ManyRawPtr: u8_ty });
                }
                if (prim := isPrimCastType(sym)) {
                    return cg.pool.pushType(prim);
                }
                if (aids.len == 1
                    && (isZigArbitraryIntTypeName(sym)
                        || std.mem.eql(u8, sym, "f16")
                        || std.mem.eql(u8, sym, "f80")
                        || std.mem.eql(u8, sym, "f128"))
                    && !cg.locals.contains(sym)
                    && !cg.fn_sigs.contains(sym)
                    && !cg.globals.contains(sym)
                    && !cg.modular_imported_symbols.contains(sym))
                {
                    return cg.pool.pushType(TypeNode{ Ref: fid });
                }
                if (cg.enum_defs.contains(sym) && aids.len == 1) {
                    return cg.pool.pushType(TypeNode{ Ref: fid });
                }

                // Resolve function signature (including overloaded `fn_sigs_all`)
                const sig_fid = resolveOverloadedFnSig(cg, sym, aids.len)?;
                if (sig_fid != NO_NODE) {
                    const sig = cg.pool.getFunc(sig_fid);
                    if (sig.return_type != NO_NODE) {
                        switch (cg.pool.getType(sig.return_type)) {
                            .Ref => |rid| {
                                const rsym = cg.astIdentText(rid);
                                const pids = cg.pool.getIdSlice(sig.params);
                                let pi: usize = 0;
                                while (pi < pids.len) : (pi += 1) {
                                    const p = cg.pool.getParam(pids[pi]);
                                    const p_ty = unwrapBorrowOnly(cg, p.ty);
                                    if (p_ty != NO_NODE) {
                                        switch (cg.pool.getType(p_ty)) {
                                            .Ref => |pid| {
                                                if (std.mem.eql(u8, cg.astIdentText(pid), rsym) && pi < aids.len) {
                                                    const arg_ty = inferCpTypeWithMock(cg, aids[pi], mock_types)?;
                                                    if (arg_ty != NO_NODE) return arg_ty;
                                                }
                                            },
                                            else => {},
                                        }
                                    }
                                }
                            },
                            else => {},
                        }
                        if (cg.in_try_region) {
                            switch (cg.pool.getType(sig.return_type)) {
                                .ResultType => |rt| return rt.ok_ty,
                                else => {},
                            }
                        }
                        return sig.return_type;
                    }
                } else if (!cg.current_class_name.isEmpty()) {
                    const lm_opt = lookupMethod(cg, cg.strSlice(cg.current_class_name), sym)?;
                    if (lm := lm_opt) {
                        if (lm.ret_ty != NO_NODE) {
                            if (cg.in_try_region) {
                                switch (cg.pool.getType(lm.ret_ty)) {
                                    .ResultType => |rt| return rt.ok_ty,
                                    else => {},
                                }
                            }
                            return lm.ret_ty;
                        }
                    }
                }
            },
            .Member => |mid| {
                const mem_ret = inferMemberCallType(cg, mid, aids, mock_types)?;
                if (mem_ret != NO_NODE) return mem_ret;
            },
            else => {},
        }
    }

    // Function pointer / callable expression fallback
    let callee_ty = unwrapBorrowOnly(cg, inferCpTypeWithMock(cg, callee_id, mock_types)?);
    if (callee_ty != NO_NODE) {
        switch (cg.pool.getType(callee_ty)) {
            .Ref => |rid| {
                if (ta_id := cg.type_aliases.get(cg.astIdentText(rid))) {
                    callee_ty = cg.pool.getTypeAlias(ta_id).target_ty;
                }
            },
            else => {},
        }
        if (callee_ty != NO_NODE) {
            switch (cg.pool.getType(callee_ty)) {
                .Fn => |ft| return ft.ret,
                .CFn => |ft| return ft.ret,
                else => {},
            }
        }
    }
    return NO_NODE;
}


fn inferArrowReturn(
    cg: *Codegen,
    arrow_id: u32,
    param_sym: []const u8,
    mock_types: *ManagedStringMap<TypeId>,
): RaiiColError!TypeId {
    const arr = cg.pool.getArrowExpr(arrow_id);
    let sub_mock = cloneMockMap(cg.alloc, mock_types)?;
    const pids = cg.pool.getIdSlice(arr.params);
    if (pids.len > 0) {
        switch (cg.pool.getPattern(pids[0])) {
            .Ident => |pid| {
                sub_mock.put(cg.astIdentText(pid), typeFromNameStatic(cg, param_sym)?)?;
            },
            else => {},
        }
    }
    switch (arr.body) {
        .Expr => |e| return inferCpTypeWithMock(cg, e, &sub_mock),
        .Block => |b| {
            const sids = cg.pool.getIdSlice(b.body);
            if (sids.len > 0) {
                switch (cg.pool.getStmt(sids[sids.len - 1])) {
                    .Return => |r| {
                        if (r.arg != NO_NODE) return inferCpTypeWithMock(cg, r.arg, &sub_mock);
                    },
                    else => {},
                }
            }
            return cg.pool.pushType(TypeNode.Void);
        },
    }
}

fn inferMemberCallType(
    cg: *Codegen,
    mid: u32,
    aids: []const u32,
    mock_types: *ManagedStringMap<TypeId>,
): RaiiColError!TypeId {
    const mem = cg.pool.getMemberExpr(mid);
    const prop_owned = OwnedBytes.fromSlice(cg.alloc, cg.astIdentText(mem.prop))?;
    const prop = prop_owned.asSlice();
    if (std.mem.eql(u8, prop, "toString") && aids.len == 0) {
        return cg.pool.pushType(TypeNode.String);
    }

    // 1. Sync primitives (Mutex / RwLock / Atomic / Guards)
    const raw_oty = inferCpTypeWithMock(cg, mem.obj, mock_types)?;
    const oty = unwrapBorrowSharedPtr(cg, raw_oty);
    if (oty != NO_NODE) {
        switch (cg.pool.getType(oty)) {
            .Ref => |id| {
                const sym = cg.astIdentText(id);
                const sync_ty = inferSyncPrimitiveCall(cg, sym, prop, mem.prop.span)?;
                if (sync_ty != NO_NODE) return sync_ty;
                if (std.mem.startsWith(u8, sym, "Mutex<") && sym[sym.len - 1] == '>'
                    && std.mem.eql(u8, prop, "withLock") && aids.len > 0)
                {
                    switch (cg.pool.getExpr(aids[0])) {
                        .Arrow => |aid| return inferArrowReturn(cg, aid, sym[6 .. sym.len - 1], mock_types),
                        else => {},
                    }
                } else if (std.mem.startsWith(u8, sym, "RwLock<") && sym[sym.len - 1] == '>'
                    && (std.mem.eql(u8, prop, "withRead") || std.mem.eql(u8, prop, "withWrite")) && aids.len > 0)
                {
                    switch (cg.pool.getExpr(aids[0])) {
                        .Arrow => |aid| return inferArrowReturn(cg, aid, sym[7 .. sym.len - 1], mock_types),
                        else => {},
                    }
                }
            },
            else => {},
        }
    }

    // 2. Slice `.split(index)`
    if (std.mem.eql(u8, prop, "split") && aids.len == 1) {
        let arg_is_int = false;
        switch (cg.pool.getExpr(aids[0])) {
            .Lit => |l| {
                switch (l) {
                    .Int => { arg_is_int = true; },
                    else => {},
                }
            },
            else => {
                arg_is_int = isIntTypeId(cg, inferCpTypeWithMock(cg, aids[0], mock_types)?);
            },
        }
        if (arg_is_int && raw_oty != NO_NODE) {
            let cur = raw_oty;
            let is_const = false;
            let elem_ty: TypeId = NO_NODE;
            while (cur != NO_NODE) {
                switch (cg.pool.getType(cur)) {
                    .BorrowType => |bt| {
                        if (!bt.is_mut) is_const = true;
                        cur = bt.inner;
                    },
                    .RawPtr => |rp| {
                        if (rp.depth == 1) { cur = rp.inner; } else break;
                    },
                    .Shared => |inner| { cur = inner; },
                    .Array => |elem| { elem_ty = elem; break; },
                    .FixedArray => |fa| { elem_ty = fa.elem; break; },
                    else => break,
                }
            }
            if (elem_ty != NO_NODE) {
                const arr_ty = cg.pool.pushType(TypeNode{ Array: elem_ty })?;
                const slice_ty = if (is_const)
                    cg.pool.pushType(TypeNode{
                        BorrowType: BorrowTypeNode{ inner: arr_ty, is_mut: false, lifetimes: IdRange.empty() },
                    })?
                else
                    arr_ty;
                const pair: [2]u32 = [ slice_ty, slice_ty ];
                return cg.pool.pushType(TypeNode{ Tuple: cg.pool.pushIdList(&pair)? });
            }
        }
    }

    // 3. Static receiver / Ident-headed member calls
    if (mem.obj != NO_NODE) {
        switch (cg.pool.getExpr(mem.obj)) {
            .Ident => |oid| {
                const osym = cg.astIdentText(oid);
                if ((std.mem.eql(u8, osym, "string") || std.mem.eql(u8, osym, "String"))
                    && std.mem.eql(u8, prop, "from"))
                {
                    return cg.pool.pushType(TypeNode.String);
                }
                if (std.mem.eql(u8, osym, "reflect")
                    && (std.mem.eql(u8, prop, "hasMethod")
                        || std.mem.eql(u8, prop, "hasField")
                        || std.mem.eql(u8, prop, "has")))
                {
                    return cg.pool.pushType(TypeNode.Bool);
                }
                if (std.mem.eql(u8, osym, "spawn") && std.mem.eql(u8, prop, "cpu")) {
                    return mkRefType(cg, mem.prop.span, "Task");
                }
                if (std.mem.eql(u8, osym, "JSON")) {
                    if (std.mem.eql(u8, prop, "stringify") || std.mem.eql(u8, prop, "encode")) {
                        return cg.pool.pushType(TypeNode.String);
                    }
                    if (std.mem.eql(u8, prop, "parse") || std.mem.eql(u8, prop, "decode")) {
                        if (aids.len > 0) {
                            switch (cg.pool.getExpr(aids[0])) {
                                .TypeVal => |tv| return cg.pool.pushType(TypeNode{ ErrorUnion: tv.target_ty }),
                                .Ident => |id| {
                                    const s = cg.astIdentText(id);
                                    const is_t = isPrimCastType(s) != null
                                        || std.mem.eql(u8, s, "string")
                                        || cg.class_defs.contains(s)
                                        || cg.enum_defs.contains(s)
                                        || cg.trait_defs.contains(s)
                                        || (!cg.locals.contains(s)
                                            && !cg.globals.contains(s)
                                            && s.len > 0 && s[0] >= 'A' && s[0] <= 'Z');
                                    if (is_t) {
                                        const r = cg.pool.pushType(TypeNode{ Ref: id })?;
                                        return cg.pool.pushType(TypeNode{ ErrorUnion: r });
                                    }
                                },
                                else => {},
                            }
                        }
                        const jv = mkRefType(cg, mem.prop.span, "JsonValue")?;
                        return cg.pool.pushType(TypeNode{ ErrorUnion: jv });
                    }
                }

                // Enum static/method call
                const oid_base = splitBaseName(osym);
                const res_base = resolveTypeAliasSym(cg, oid_base);
                const en_opt = cg.enum_defs.get(osym) orelse cg.enum_defs.get(res_base);
                if (en_id := en_opt) {
                    if (std.mem.eql(u8, prop, "fromName")
                        || std.mem.eql(u8, prop, "fromString")
                        || std.mem.eql(u8, prop, "get"))
                    {
                        const r = cg.pool.pushType(TypeNode{ Ref: oid })?;
                        return cg.pool.pushType(TypeNode{ Optional: r });
                    }
                    if (std.mem.eql(u8, prop, "has")) return cg.pool.pushType(TypeNode.Bool);
                    const en = cg.pool.getEnum(en_id);
                    const mids = cg.pool.getIdSlice(en.methods);
                    let mi: usize = 0;
                    while (mi < mids.len) : (mi += 1) {
                        const m = cg.pool.getFunc(mids[mi]);
                        if (std.mem.eql(u8, cg.astIdentText(m.ident), prop)) {
                            if (m.return_type == NO_NODE) return NO_NODE;
                            return resolveThisType(cg, m.return_type, osym);
                        }
                    }
                    const vids = cg.pool.getIdSlice(en.variants);
                    if (vids.len == 0) return cg.pool.pushType(TypeNode{ Ref: oid });
                    let vi: usize = 0;
                    while (vi < vids.len) : (vi += 1) {
                        if (std.mem.eql(u8, cg.astIdentText(cg.pool.getEnumVariant(vids[vi]).ident), prop)) {
                            return cg.pool.pushType(TypeNode{ Ref: oid });
                        }
                    }
                    return NO_NODE;
                }

                // Class/var method lookup
                let tname_opt: ([]const u8)? = null;
                if (mty := mock_types.get(osym)) {
                    const m_unw = unwrapBorrowOnly(cg, mty);
                    if (m_unw != NO_NODE) {
                        switch (cg.pool.getType(m_unw)) {
                            .Ref => |rid| { tname_opt = cg.astIdentText(rid); },
                            .BoxDyn => |rid| { tname_opt = cg.astIdentText(rid); },
                            else => {},
                        }
                    }
                } else {
                    tname_opt = resolveVarTypeName(cg, osym);
                    if (tname_opt == null) {
                        if (cg.class_defs.contains(oid_base)) {
                            tname_opt = osym;
                        } else if (cg.class_defs.contains(res_base)) {
                            tname_opt = res_base;
                        }
                    }
                }
                if (tname := tname_opt) {
                    const lm_opt = lookupMethod(cg, tname, prop)?;
                    if (lm := lm_opt) {
                        if (lm.ret_ty != NO_NODE) {
                            const rt = resolveThisType(cg, lm.ret_ty, tname)?;
                            if (cg.in_try_region) {
                                switch (cg.pool.getType(rt)) {
                                    .ResultType => |res_t| return res_t.ok_ty,
                                    else => {},
                                }
                            }
                            return rt;
                        }
                    }
                }

                // Imported namespace function signature
                const ns_fid = cg.lookupImportedNsFnSig(osym, prop);
                if (ns_fid != NO_NODE) {
                    const sig = cg.pool.getFunc(ns_fid);
                    if (sig.return_type != NO_NODE) {
                        if (cg.in_try_region) {
                            switch (cg.pool.getType(sig.return_type)) {
                                .ResultType => |res_t| return res_t.ok_ty,
                                else => {},
                            }
                        }
                        return sig.return_type;
                    }
                }

                // Builtin container & reflection methods
                if (std.mem.eql(u8, prop, "get")) {
                    const u_oty = unwrapBorrowOnly(cg, raw_oty);
                    if (u_oty != NO_NODE) {
                        switch (cg.pool.getType(u_oty)) {
                            .Map => |tp| return cg.pool.pushType(TypeNode{ Optional: tp.val }),
                            .Dict => |tp| return cg.pool.pushType(TypeNode{ Optional: tp.val }),
                            else => {},
                        }
                    }
                    return NO_NODE;
                }
                if (std.mem.eql(u8, prop, "push")
                    || std.mem.eql(u8, prop, "clear")
                    || std.mem.eql(u8, prop, "put_all"))
                {
                    return cg.pool.pushType(TypeNode.Void);
                }
                if (std.mem.eql(u8, prop, "has")
                    || std.mem.eql(u8, prop, "delete")
                    || std.mem.eql(u8, prop, "includes"))
                {
                    return cg.pool.pushType(TypeNode.Bool);
                }
                if (std.mem.eql(u8, prop, "pop")) {
                    const u_oty = unwrapBorrowOnly(cg, raw_oty);
                    if (u_oty != NO_NODE) {
                        switch (cg.pool.getType(u_oty)) {
                            .Array => |elem| return cg.pool.pushType(TypeNode{ Optional: elem }),
                            else => {},
                        }
                    }
                }
                if (std.mem.eql(u8, prop, "getField")) {
                    if (tn := resolveVarTypeName(cg, osym)) {
                        if (std.mem.eql(u8, tn, "TypeInfo")) {
                            const fi = mkRefType(cg, Span.empty(), "FieldInfo")?;
                            return cg.pool.pushType(TypeNode{ Optional: fi });
                        }
                    }
                }
                if (std.mem.eql(u8, prop, "getMethod")) {
                    if (tn := resolveVarTypeName(cg, osym)) {
                        if (std.mem.eql(u8, tn, "TypeInfo")) {
                            const mi = mkRefType(cg, Span.empty(), "MethodInfo")?;
                            return cg.pool.pushType(TypeNode{ Optional: mi });
                        }
                    }
                }
            },
            else => {
                if (oty != NO_NODE) {
                    let rname_opt: ([]const u8)? = null;
                    switch (cg.pool.getType(oty)) {
                        .Ref => |rid| { rname_opt = cg.astIdentText(rid); },
                        .BoxDyn => |rid| { rname_opt = cg.astIdentText(rid); },
                        else => {},
                    }
                    if (rname := rname_opt) {
                        const base = splitBaseName(rname);
                        const res_base = resolveTypeAliasSym(cg, base);
                        let lm_opt = lookupMethod(cg, rname, prop)?;
                        if (lm_opt == null && !std.mem.eql(u8, res_base, rname)) {
                            lm_opt = lookupMethod(cg, res_base, prop)?;
                        }
                        if (lm := lm_opt) {
                            if (lm.ret_ty != NO_NODE) {
                                const rt = resolveThisType(cg, lm.ret_ty, rname)?;
                                if (cg.in_try_region) {
                                    switch (cg.pool.getType(rt)) {
                                        .ResultType => |res_t| return res_t.ok_ty,
                                        else => {},
                                    }
                                }
                                return rt;
                            }
                        }
                    }
                }
            },
        }
    }
    return NO_NODE;
}

// ============================================================================
// Member, Binary, Match, Object & Block Expression Inference Helpers
// ============================================================================

fn inferMemberExprType(
    cg: *Codegen,
    mid: u32,
    mock_types: *ManagedStringMap<TypeId>,
): RaiiColError!TypeId {
    const mem = cg.pool.getMemberExpr(mid);
    const prop_owned = OwnedBytes.fromSlice(cg.alloc, cg.astIdentText(mem.prop))?;
    const prop = prop_owned.asSlice();
    if (std.mem.eql(u8, prop, "length") || std.mem.eql(u8, prop, "len")) {
        return cg.pool.pushType(TypeNode.USize);
    }

    const raw_oty = inferCpTypeWithMock(cg, mem.obj, mock_types)?;
    const obj_ty = unwrapBorrowSharedPtr(cg, raw_oty);
    if (obj_ty != NO_NODE) {
        switch (cg.pool.getType(obj_ty)) {
            .Map, .Dict, .Set => {
                if (std.mem.eql(u8, prop, "size")) return cg.pool.pushType(TypeNode.I32);
            },
            .Object => |fields| {
                const fids = cg.pool.getIdSlice(fields);
                let i: usize = 0;
                while (i < fids.len) : (i += 1) {
                    const f = cg.pool.getField(fids[i]);
                    if (std.mem.eql(u8, cg.astIdentText(f.ident), prop)) return f.ty;
                }
            },
            .Ref => |id| {
                const tname = cg.astIdentText(id);
                if (cg.enum_defs.contains(tname)) {
                    if (std.mem.eql(u8, prop, "name")) return cg.pool.pushType(TypeNode.String);
                    if (std.mem.eql(u8, prop, "value")) return cg.pool.pushType(TypeNode.I32);
                }
                let guard_inner: ([]const u8)? = null;
                if (std.mem.startsWith(u8, tname, "LockGuard<") && tname[tname.len - 1] == '>') {
                    guard_inner = tname[10 .. tname.len - 1];
                } else if (std.mem.startsWith(u8, tname, "ReadGuard<") && tname[tname.len - 1] == '>') {
                    guard_inner = tname[10 .. tname.len - 1];
                } else if (std.mem.startsWith(u8, tname, "WriteGuard<") && tname[tname.len - 1] == '>') {
                    guard_inner = tname[11 .. tname.len - 1];
                }
                if (inner_cls := guard_inner) {
                    const fty = lookupClassFieldType(cg, inner_cls, prop);
                    if (fty != NO_NODE) return fty;
                }
                const fty = lookupClassFieldType(cg, tname, prop);
                if (fty != NO_NODE) return fty;
                const rty = lookupReflectMemberType(cg, tname, prop)?;
                if (rty != NO_NODE) return rty;
            },
            else => {},
        }
    }

    if (mem.obj != NO_NODE) {
        switch (cg.pool.getExpr(mem.obj)) {
            .Ident => |oid| {
                const osym = cg.astIdentText(oid);
                if (mty := mock_types.get(osym)) {
                    const m_unw = unwrapBorrowOnly(cg, mty);
                    if (m_unw != NO_NODE) {
                        switch (cg.pool.getType(m_unw)) {
                            .Ref => |rid| {
                                const fty = lookupClassFieldType(cg, cg.astIdentText(rid), prop);
                                if (fty != NO_NODE) return fty;
                            },
                            .BoxDyn => |rid| {
                                const fty = lookupClassFieldType(cg, cg.astIdentText(rid), prop);
                                if (fty != NO_NODE) return fty;
                            },
                            else => {},
                        }
                    }
                }
                if (vty_raw := cg.var_types.get(osym)) {
                    const vty = unwrapBorrowOnly(cg, vty_raw);
                    if (vty != NO_NODE) {
                        switch (cg.pool.getType(vty)) {
                            .Object => |fields| {
                                const fids = cg.pool.getIdSlice(fields);
                                let i: usize = 0;
                                while (i < fids.len) : (i += 1) {
                                    const f = cg.pool.getField(fids[i]);
                                    if (std.mem.eql(u8, cg.astIdentText(f.ident), prop)) return f.ty;
                                }
                            },
                            else => {},
                        }
                    }
                }
                const direct_fty = lookupClassFieldType(cg, osym, prop);
                if (direct_fty != NO_NODE) return direct_fty;
                if (cg.enum_defs.contains(osym) || cg.error_sets.contains(osym)) {
                    return cg.pool.pushType(TypeNode{ Ref: oid });
                }
                if (tname := resolveVarTypeName(cg, osym)) {
                    if (std.mem.eql(u8, tname, "Error")) {
                        if (std.mem.eql(u8, prop, "code")) return cg.pool.pushType(TypeNode.I32);
                        if (std.mem.eql(u8, prop, "msg")) return cg.pool.pushType(TypeNode.String);
                    }
                    const rty = lookupReflectMemberType(cg, tname, prop)?;
                    if (rty != NO_NODE) return rty;
                    const fty = lookupClassFieldType(cg, tname, prop);
                    if (fty != NO_NODE) return fty;
                }
            },
            else => {},
        }
    }
    return NO_NODE;
}

fn inferBinExprType(
    cg: *Codegen,
    span: Span,
    op: BinaryOp,
    left: ExprId,
    right: ExprId,
    mock_types: *ManagedStringMap<TypeId>,
): RaiiColError!TypeId {
    if (op == BinaryOp.Pipe) {
        const l_ty = inferCpTypeWithMock(cg, left, mock_types)?;
        const pipe_ref = cg.pool.internStr("__pipe_mock")?;
        const transformed = cg.pool.transformPipelineRhs(right, pipe_ref)?;
        let next_mocks = cloneMockMap(cg.alloc, mock_types)?;
        if (l_ty != NO_NODE) {
            next_mocks.put("__pipe_mock", l_ty)?;
        }
        return inferCpTypeWithMock(cg, transformed, &next_mocks);
    }
    if (op == BinaryOp.Repeat) {
        return inferCpTypeWithMock(cg, left, mock_types);
    }
    if (op == BinaryOp.Add) {
        let cur = left;
        let has_str = false;
        let last_ty: TypeId = NO_NODE;
        while (cur != NO_NODE) {
            switch (cg.pool.getExpr(cur)) {
                .Bin => |lb| {
                    if (lb.op != BinaryOp.Add) break;
                    const rt = inferCpTypeWithMock(cg, lb.right, mock_types)?;
                    if (rt != NO_NODE && cg.pool.getType(rt) == .String) has_str = true;
                    if (last_ty == NO_NODE && rt != NO_NODE) last_ty = rt;
                    cur = lb.left;
                },
                else => break,
            }
        }
        const l_ty = inferCpTypeWithMock(cg, cur, mock_types)?;
        const r_ty = inferCpTypeWithMock(cg, right, mock_types)?;
        if (has_str
            || (l_ty != NO_NODE && cg.pool.getType(l_ty) == .String)
            || (r_ty != NO_NODE && cg.pool.getType(r_ty) == .String))
        {
            return cg.pool.pushType(TypeNode.String);
        }
        if (l_ty != NO_NODE) return l_ty;
        if (r_ty != NO_NODE) return r_ty;
        return last_ty;
    }
    if (op == BinaryOp.Concat) {
        let cur = left;
        while (cur != NO_NODE) {
            switch (cg.pool.getExpr(cur)) {
                .Bin => |lb| {
                    if (lb.op != BinaryOp.Concat) break;
                    cur = lb.left;
                },
                else => break,
            }
        }
        const l_ty = inferCpTypeWithMock(cg, cur, mock_types)?;
        if (l_ty != NO_NODE) return l_ty;
        return inferCpTypeWithMock(cg, right, mock_types);
    }
    switch (op) {
        .Eq, .NotEq, .Lt, .Gt, .LtEq, .GtEq => {
            const l_ty = inferCpTypeWithMock(cg, left, mock_types)?;
            const r_ty = inferCpTypeWithMock(cg, right, mock_types)?;
            if ((l_ty != NO_NODE && isVectorType(cg, l_ty))
                || (r_ty != NO_NODE && isVectorType(cg, r_ty)))
            {
                return mkRefType(cg, span, "@Vector(bool)");
            }
            return cg.pool.pushType(TypeNode.Bool);
        },
        .LogicalAnd, .LogicalOr => return cg.pool.pushType(TypeNode.Bool),
        else => {},
    }
    const l_ty = inferCpTypeWithMock(cg, left, mock_types)?;
    const r_ty = inferCpTypeWithMock(cg, right, mock_types)?;
    if (l_ty != NO_NODE && isVectorType(cg, l_ty)) return l_ty;
    if (r_ty != NO_NODE && isVectorType(cg, r_ty)) return r_ty;
    return if (l_ty != NO_NODE) l_ty else r_ty;
}

fn inferMatchExprType(
    cg: *Codegen,
    mid: u32,
    mock_types: *ManagedStringMap<TypeId>,
): RaiiColError!TypeId {
    const m = cg.pool.getMatchExpr(mid);
    const disc_ty = inferCpTypeWithMock(cg, m.disc, mock_types)?;
    const aids = cg.pool.getIdSlice(m.arms);
    let i: usize = 0;
    while (i < aids.len) : (i += 1) {
        const arm = cg.pool.getMatchArm(aids[i]);
        let arm_mocks = cloneMockMap(cg.alloc, mock_types)?;
        if (arm.pat != NO_NODE) {
            switch (cg.pool.getPattern(arm.pat)) {
                .TypeMatch => |tm| {
                    arm_mocks.put(cg.astIdentText(tm.ident), tm.ty)?;
                },
                .Err => |ip| {
                    if (ip != NO_NODE) {
                        switch (cg.pool.getPattern(ip)) {
                            .TypeMatch => |tm| {
                                arm_mocks.put(cg.astIdentText(tm.ident), tm.ty)?;
                            },
                            .Binding => |bp| {
                                if (bp.subpat != NO_NODE) {
                                    switch (cg.pool.getPattern(bp.subpat)) {
                                        .Ident => |tid| {
                                            const r = cg.pool.pushType(TypeNode{ Ref: tid })?;
                                            arm_mocks.put(cg.astIdentText(bp.ident), r)?;
                                        },
                                        else => {},
                                    }
                                }
                            },
                            .Ident => |id| {
                                if (disc_ty != NO_NODE) {
                                    switch (cg.pool.getType(disc_ty)) {
                                        .ResultType => |rt| {
                                            arm_mocks.put(cg.astIdentText(id), errorTypeToCpType(cg, rt.err_ty)?)?;
                                        },
                                        else => {},
                                    }
                                }
                            },
                            else => {},
                        }
                    }
                },
                .Ident => |id| {
                    if (disc_ty != NO_NODE) {
                        switch (cg.pool.getType(disc_ty)) {
                            .ResultType => |rt| arm_mocks.put(cg.astIdentText(id), rt.ok_ty)?,
                            else => arm_mocks.put(cg.astIdentText(id), disc_ty)?,
                        }
                    }
                },
                else => {},
            }
        }
        if (arm.body != NO_NODE) {
            switch (cg.pool.getStmt(arm.body)) {
                .Expr => |e| {
                    const t = inferCpTypeWithMock(cg, e, &arm_mocks)?;
                    if (t != NO_NODE) return t;
                    if (arm.pat != NO_NODE && e != NO_NODE) {
                        switch (cg.pool.getPattern(arm.pat)) {
                            .Ident => |pid| {
                                switch (cg.pool.getExpr(e)) {
                                    .Ident => |eid| {
                                        if (std.mem.eql(u8, cg.astIdentText(pid), cg.astIdentText(eid))
                                            && disc_ty != NO_NODE)
                                        {
                                            switch (cg.pool.getType(disc_ty)) {
                                                .ResultType => |rt| return unwrapOptional(cg, rt.ok_ty),
                                                .Optional => |inner| return inner,
                                                else => return disc_ty,
                                            }
                                        }
                                    },
                                    else => {},
                                }
                            },
                            else => {},
                        }
                    }
                },
                .Block => |b| {
                    const sids = cg.pool.getIdSlice(b.body);
                    if (sids.len > 0) {
                        switch (cg.pool.getStmt(sids[sids.len - 1])) {
                            .Expr => |e| {
                                const t = inferCpTypeWithMock(cg, e, mock_types)?;
                                if (t != NO_NODE) return t;
                            },
                            else => {},
                        }
                    }
                },
                else => {},
            }
        }
    }
    return NO_NODE;
}

fn inferObjectExprType(
    cg: *Codegen,
    fields: IdRange,
    mock_types: *ManagedStringMap<TypeId>,
): RaiiColError!TypeId {
    const fids = cg.pool.getIdSlice(fields);
    let all_positional = fids.len > 0;
    let i: usize = 0;
    while (i < fids.len) : (i += 1) {
        const f = cg.pool.getObjectField(fids[i]);
        if (f.key != null || f.is_spread) {
            all_positional = false;
            break;
        }
    }
    if (all_positional) {
        let tys = ManagedVec<u32>.init(cg.alloc);
        let j: usize = 0;
        while (j < fids.len) : (j += 1) {
            let t = inferCpTypeWithMock(cg, cg.pool.getObjectField(fids[j]).val, mock_types)?;
            if (t == NO_NODE) t = cg.pool.pushType(TypeNode.Any)?;
            tys.push(t)?;
        }
        return cg.pool.pushType(TypeNode{ Tuple: cg.pool.pushIdList(tys.asSlice())? });
    }

    let out_fields = ManagedVec<u32>.init(cg.alloc);
    let idx: usize = 0;
    while (idx < fids.len) : (idx += 1) {
        const f = cg.pool.getObjectField(fids[idx]);
        if (f.is_spread) {
            const sub_ty = inferCpTypeWithMock(cg, f.val, mock_types)?;
            if (sub_ty != NO_NODE) {
                switch (cg.pool.getType(sub_ty)) {
                    .Object => |sub_range| {
                        const sfids = cg.pool.getIdSlice(sub_range);
                        let si: usize = 0;
                        while (si < sfids.len) : (si += 1) {
                            upsertFieldId(cg, &out_fields, sfids[si])?;
                        }
                    },
                    else => {},
                }
            }
        } else if (k := f.key) {
            let ty = inferCpTypeWithMock(cg, f.val, mock_types)?;
            if (ty == NO_NODE) ty = cg.pool.pushType(TypeNode.Any)?;
            const new_fid = cg.pool.pushField(Field{
                span: k.span,
                ident: k,
                ty: ty,
                meta: IdRange.empty(),
                default_expr: NO_NODE,
                is_pub: true,
                is_static: false,
            })?;
            upsertFieldId(cg, &out_fields, new_fid)?;
        } else {
            let ty = inferCpTypeWithMock(cg, f.val, mock_types)?;
            if (ty == NO_NODE) ty = cg.pool.pushType(TypeNode.Any)?;
            let idx_buf = OwnedBytes.init(cg.alloc);
            idx_buf.appendFmt("{d}", .{idx})?;
            const k_id = cg.pool.makeIdent(Span.empty(), idx_buf.asSlice())?;
            const new_fid = cg.pool.pushField(Field{
                span: Span.empty(),
                ident: k_id,
                ty: ty,
                meta: IdRange.empty(),
                default_expr: NO_NODE,
                is_pub: true,
                is_static: false,
            })?;
            out_fields.push(new_fid)?;
        }
    }
    return cg.pool.pushType(TypeNode{ Object: cg.pool.pushIdList(out_fields.asSlice())? });
}


fn inferBlockExprType(
    cg: *Codegen,
    b: BlockStmt,
    mock_types: *ManagedStringMap<TypeId>,
): RaiiColError!TypeId {
    let local_mocks = cloneMockMap(cg.alloc, mock_types)?;
    const sids = cg.pool.getIdSlice(b.body);
    let i: usize = 0;
    while (i < sids.len) : (i += 1) {
        switch (cg.pool.getStmt(sids[i])) {
            .Var => |vid| {
                const vd = cg.pool.getVarDecl(vid);
                if (vd.pat != NO_NODE) {
                    switch (cg.pool.getPattern(vd.pat)) {
                        .Ident => |id| {
                            let vty = vd.ty;
                            if (vty == NO_NODE && vd.init_expr != NO_NODE) {
                                vty = inferCpTypeWithMock(cg, vd.init_expr, &local_mocks)?;
                            }
                            if (vty != NO_NODE) {
                                local_mocks.put(cg.astIdentText(id), vty)?;
                            }
                        },
                        else => {},
                    }
                }
            },
            else => {},
        }
    }
    if (sids.len > 0) {
        switch (cg.pool.getStmt(sids[sids.len - 1])) {
            .Expr => |e| return inferCpTypeWithMock(cg, e, &local_mocks),
            .Return => |r| {
                if (r.arg != NO_NODE) return inferCpTypeWithMock(cg, r.arg, &local_mocks);
            },
            else => {},
        }
    }
    return cg.pool.pushType(TypeNode.Void);
}

