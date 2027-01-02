// cpc_cp/src/codegen/expr/error_flow.cp
// 1:1 lossless port of `cpc/src/codegen/expr/error_flow.rs` + `generate_err_value`
// from `pattern.rs` + `should_lower_bare_dot_return_as_error` from `stmt.rs`.
// Emits `?` (`try` / error & optional bubbling), `? fallback`, `??` (`orelse`),
// `catch` (native error union & `CpResult`), `ErrWrap`, `Box.new`, `downcast`,
// `EnumInit` (struct/enum/union literals), and discard-catch statements.

import std from "std";
import {
    OwnedBytes, ManagedVec, ManagedStringMap, RaiiColError,
} from "cap:col";
import { Span, NO_NODE } from "../../span.cp";
import {
    IdRange, Ident, TypeId, TypeNode, ErrorType, ArraySize, FixedArrayType,
    ExprId, Expr, Lit, BinaryOp, StmtId, EnumInitExpr,
} from "../../ast.cp";
import {
    appendEscapedZigIdent, isAllCapsConstIdent,
} from "../zig_escape.cp";
import { Codegen, CgStr } from "../state.cp";
import {
    splitBeforeGenericOrCall, resolveTypeAliasSym, isErrorSetName,
    mapErrorType, isNativeErrorUnionErr, errorTypeToCpType,
    verifyErrorTypeCompatibility, mapTypeName, mapTypeToOwned,
    isClassField, isStaticClassField, resolveVarTypeName,
    substituteGenericType, fixedOrVecElemType,
} from "../types_map.cp";
import { inferCpType } from "../types_infer.cp";
import { checkBorrowOnExpr } from "../borrow.cp";
import { emitStmt } from "../stmt.cp";
import {
    emitExprWithExpectedTuple, emitExprWithExpectedFixedArray,
} from "./call_spawn.cp";
import {
    emitBoxNewExpr, emitDowncastExpr, emitEnumInitExpr,
} from "./error_flow_init.cp";
import {
    emitExprToOwned, escapeZigStringCompat,
} from "./mod.cp";

fn isAsciiUpper(b: u8): bool {
    return b >= 'A' && b <= 'Z';
}

fn isAsciiLower(b: u8): bool {
    return b >= 'a' && b <= 'z';
}

fn isAsciiDigit(b: u8): bool {
    return b >= '0' && b <= '9';
}

pub fn isSentinelStrType(cg: *Codegen, ty_id: TypeId): bool {
    if (ty_id == NO_NODE) return false;
    switch (cg.pool.getType(ty_id)) {
        .CStr, .SentinelPtr, .SentinelSlice => return true,
        .Ref => |id| return std.mem.eql(u8, cg.astIdentText(id), "cstring"),
        .Optional => |inner| return isSentinelStrType(cg, inner),
        .ErrorUnion => |inner| return isSentinelStrType(cg, inner),
        .BorrowType => |bt| return isSentinelStrType(cg, bt.inner),
        .ResultType => |rt| return isSentinelStrType(cg, rt.ok_ty),
        else => return false,
    }
}

fn isPrimTypeIdent(sym: []const u8): bool {
    const prims: [25]([]const u8) = [
        "i8", "u8", "i16", "u16", "i32", "u32", "i64", "u64",
        "i128", "u128", "isize", "usize", "f16", "f32", "f64",
        "f80", "f128", "bool", "void", "string", "anyopaque",
        "type", "anyerror", "noreturn", "c_int",
    ];
    let i: usize = 0;
    while (i < prims.len) : (i += 1) {
        if (std.mem.eql(u8, sym, prims[i])) return true;
    }
    if (std.mem.startsWith(u8, sym, "c_")) return true;
    if (sym.len > 1 && (sym[0] == 'u' || sym[0] == 'i')) {
        let k: usize = 1;
        while (k < sym.len) : (k += 1) {
            if (!isAsciiDigit(sym[k])) return false;
        }
        return true;
    }
    return false;
}

pub fn isZigTypeCtorProp(prop: []const u8): bool {
    const ctors: [32]([]const u8) = [
        "ArrayList", "ArrayListUnmanaged", "ArrayListAligned", "ArrayListAlignedUnmanaged",
        "Managed", "Unmanaged", "BabyList",
        "AutoHashMap", "AutoHashMapUnmanaged",
        "StringHashMap", "StringHashMapUnmanaged", "AutoArrayHashMap", "AutoArrayHashMapUnmanaged",
        "StringArrayHashMap", "StringArrayHashMapUnmanaged", "ArrayHashMap", "ArrayHashMapUnmanaged",
        "HashMap", "HashMapUnmanaged", "MultiArrayList", "PriorityQueue",
        "SegmentedList", "DoublyLinkedList", "SinglyLinkedList", "BoundedArray",
        "EnumMap", "EnumArray", "EnumSet", "TailQueue", "Treap", "MemoryPool", "Value",
    ];
    let i: usize = 0;
    while (i < ctors.len) : (i += 1) {
        if (std.mem.eql(u8, prop, ctors[i])) return true;
    }
    return false;
}

pub fn isClassExtraZigValueConst(cg: *Codegen, obj_expr: ExprId, prop: []const u8): bool {
    if (obj_expr == NO_NODE || prop.len == 0) return false;
    const cls_name = switch (cg.pool.getExpr(obj_expr)) {
        .Ident => |id| cg.astIdentText(id),
        else => return false,
    };
    const cid = cg.class_defs.get(cls_name) orelse return false;
    const cls = cg.pool.getClass(cid);
    const ezids = cg.pool.getIdSlice(cls.extra_zig);
    let zi: usize = 0;
    while (zi < ezids.len) : (zi += 1) {
        let s = std.mem.trimStart(u8, cg.astStrText(cg.pool.getStr(ezids[zi])), " \t\r\n");
        while (true) {
            if (std.mem.startsWith(u8, s, "pub ")) {
                s = std.mem.trimStart(u8, s[4..], " \t");
            } else if (std.mem.startsWith(u8, s, "export ")) {
                s = std.mem.trimStart(u8, s[7..], " \t");
            } else if (std.mem.startsWith(u8, s, "extern ")) {
                s = std.mem.trimStart(u8, s[7..], " \t");
            } else if (std.mem.startsWith(u8, s, "threadlocal ")) {
                s = std.mem.trimStart(u8, s[12..], " \t");
            } else {
                break;
            }
        }
        let is_var = false;
        let rest: []const u8 = "";
        if (std.mem.startsWith(u8, s, "const ")) {
            rest = std.mem.trimStart(u8, s[6..], " \t");
        } else if (std.mem.startsWith(u8, s, "var ")) {
            rest = std.mem.trimStart(u8, s[4..], " \t");
            is_var = true;
        } else {
            continue;
        }
        let end: usize = 0;
        while (end < rest.len && (std.ascii.isAlphanumeric(rest[end]) || rest[end] == '_')) : (end += 1) {}
        if (end == 0 || !std.mem.eql(u8, rest[0..end], prop)) continue;
        if (is_var) return true;
        const after = std.mem.trimStart(u8, rest[end..], " \t\r\n");
        if (after.len == 0) return false;
        if (after[0] == ':') {
            const ty_rest = std.mem.trimStart(u8, after[1..], " \t\r\n");
            const is_type_kw = std.mem.startsWith(u8, ty_rest, "type")
                && (ty_rest.len == 4 || !(std.ascii.isAlphanumeric(ty_rest[4]) || ty_rest[4] == '_'));
            return !is_type_kw;
        }
        if (after[0] == '=') {
            const val_rest = std.mem.trimStart(u8, after[1..], " \t\r\n");
            if (val_rest.len == 0) return false;
            const c0 = val_rest[0];
            if (c0 == '[' || c0 == '"' || c0 == '\'' || c0 == '-' || (c0 >= '0' && c0 <= '9')) return true;
            if (std.mem.startsWith(u8, val_rest, ".{")
                || std.mem.startsWith(u8, val_rest, "true")
                || std.mem.startsWith(u8, val_rest, "false")
                || std.mem.startsWith(u8, val_rest, "null"))
            {
                return true;
            }
        }
        return false;
    }
    return false;
}

fn isTypeNamespaceRoot(cg: *Codegen, expr_id: ExprId): bool {
    if (expr_id == NO_NODE) return false;
    switch (cg.pool.getExpr(expr_id)) {
        .Ident => |o| {
            const os = cg.astIdentText(o);
            if (cg.type_param_names.contains(os) || cg.local_type_namespace_vars.contains(os)) return true;
            const is_local = cg.locals.contains(os)
                || (cg.current_fn_params.contains(os) && !cg.type_param_names.contains(os));
            if (is_local) return false;
            return std.mem.eql(u8, os, "std")
                || std.mem.eql(u8, os, "This")
                || std.mem.eql(u8, os, "Self")
                || cg.type_namespace_vars.contains(os)
                || cg.class_defs.contains(os)
                || cg.enum_defs.contains(os)
                || cg.trait_defs.contains(os)
                || cg.type_aliases.contains(os)
                || (cg.value_classes.contains(os)
                    && !isAllCapsConstIdent(os)
                    && os.len > 0 && isAsciiUpper(os[0]));
        },
        .Member => |mid| {
            const mem = cg.pool.getMemberExpr(mid);
            return isTypeNamespaceRoot(cg, mem.obj);
        },
        .Builtin => |b| {
            const bn = cg.astStrText(b.name);
            return std.mem.eql(u8, bn, "@This")
                || std.mem.eql(u8, bn, "@TypeOf")
                || std.mem.eql(u8, bn, "@FieldType")
                || std.mem.eql(u8, bn, "@Type")
                || std.mem.eql(u8, bn, "@import")
                || std.mem.eql(u8, bn, "@Child");
        },
        .Call => return isTypeExpr(cg, expr_id),
        else => return false,
    }
}

pub fn isTypeExpr(cg: *Codegen, expr_id: ExprId): bool {
    if (expr_id == NO_NODE) return false;
    switch (cg.pool.getExpr(expr_id)) {
        .TypeVal => return true,
        .Zig => |z| {
            const s = std.mem.trimStart(u8, cg.astStrText(z.code), " \t\r\n");
            return (s.len > 0 && (s[0] == '*' || s[0] == '[' || s[0] == '?'))
                || std.mem.startsWith(u8, s, "fn ")
                || std.mem.startsWith(u8, s, "fn(")
                || std.mem.startsWith(u8, s, "struct")
                || std.mem.startsWith(u8, s, "union")
                || std.mem.startsWith(u8, s, "enum")
                || std.mem.startsWith(u8, s, "packed ")
                || std.mem.startsWith(u8, s, "extern ")
                || std.mem.eql(u8, s, "anyopaque");
        },
        .Ident => |id| {
            const sym = cg.astIdentText(id);
            if (cg.type_param_names.contains(sym) || cg.local_type_namespace_vars.contains(sym)) return true;
            if (isPrimTypeIdent(sym)) return true;
            const is_local = cg.locals.contains(sym)
                || (cg.current_fn_params.contains(sym) && !cg.type_param_names.contains(sym));
            if (is_local) return false;
            if (std.mem.eql(u8, sym, "This") || std.mem.eql(u8, sym, "Self")) return true;
            const is_explicit = cg.type_aliases.contains(sym)
                || cg.class_defs.contains(sym)
                || cg.enum_defs.contains(sym)
                || cg.trait_defs.contains(sym)
                || cg.type_namespace_vars.contains(sym);
            const is_val_cls = cg.value_classes.contains(sym)
                && !isAllCapsConstIdent(sym)
                && sym.len > 0 && isAsciiUpper(sym[0]);
            if (is_explicit || is_val_cls) return true;
            if (cg.globals.contains(sym)) return false;
            return cg.in_type_expr_ctx
                && sym.len > 0 && isAsciiUpper(sym[0])
                && !isAllCapsConstIdent(sym);
        },
        .Borrow => |b| return isTypeExpr(cg, b.expr),
        .Question => |inner| return isTypeExpr(cg, inner),
        .Member => |mid| {
            const mem = cg.pool.getMemberExpr(mid);
            const ps = cg.astIdentText(mem.prop);
            const prop_upper = ps.len > 0 && isAsciiUpper(ps[0]) && !isAllCapsConstIdent(ps);
            if (!prop_upper) return false;
            if (isClassExtraZigValueConst(cg, mem.obj, ps)) return false;
            return cg.in_type_expr_ctx || isTypeExpr(cg, mem.obj) || isTypeNamespaceRoot(cg, mem.obj);
        },
        .Builtin => |b| {
            const bn = cg.astStrText(b.name);
            return std.mem.eql(u8, bn, "@This")
                || std.mem.eql(u8, bn, "@TypeOf")
                || std.mem.eql(u8, bn, "@FieldType")
                || std.mem.eql(u8, bn, "@Type")
                || std.mem.eql(u8, bn, "@Vector")
                || std.mem.eql(u8, bn, "@Int")
                || std.mem.eql(u8, bn, "@Child");
        },
        .Call => |c| {
            if (cg.in_type_expr_ctx) return true;
            if (c.callee != NO_NODE) {
                switch (cg.pool.getExpr(c.callee)) {
                    .Ident => |id| {
                        const sym = cg.astIdentText(id);
                        if (cg.class_defs.contains(sym) || cg.type_aliases.contains(sym)) return true;
                        if (isZigTypeCtorProp(sym)) return true;
                        if (cg.value_classes.contains(sym)
                            && !cg.fn_sigs.contains(sym)
                            && !isAllCapsConstIdent(sym)
                            && sym.len > 0 && isAsciiUpper(sym[0]))
                        {
                            return true;
                        }
                        return false;
                    },
                    .Member => |mid| {
                        const mem = cg.pool.getMemberExpr(mid);
                        const prop = cg.astIdentText(mem.prop);
                        if (isZigTypeCtorProp(prop)) return true;
                        if (isTypeExpr(cg, c.callee) && std.mem.indexOf(u8, prop, "__") == null) {
                            const aids = cg.pool.getIdSlice(c.args);
                            if (aids.len >= 1 && isTypeExpr(cg, aids[0])) return true;
                        }
                        return false;
                    },
                    else => {},
                }
            }
            return false;
        },
        else => return false,
    }
}

pub fn isZigTypeIdentInScope(cg: *Codegen, ty_str: []const u8): bool {
    if (!cg.modular_mode && !cg.is_lib_mode) return true;
    let s = std.mem.trim(u8, ty_str, " \t\r\n");
    while (true) {
        const prev_len = s.len;
        s = std.mem.trimStart(u8, s, " \t\r\n");
        if (s.len > 0 && (s[0] == '?' || s[0] == '*')) {
            s = s[1..];
        } else if (s.len > 0 && s[0] == '[') {
            if (close := std.mem.indexOfScalar(u8, s[1..], ']')) {
                s = s[close + 2 ..];
            } else {
                break;
            }
        } else if (std.mem.startsWith(u8, s, "const ")) {
            s = s[6..];
        } else if (std.mem.startsWith(u8, s, "allowzero ")) {
            s = s[10..];
        } else if (std.mem.startsWith(u8, s, "volatile ")) {
            s = s[9..];
        } else if (std.mem.startsWith(u8, s, "align(")) {
            if (close := std.mem.indexOfScalar(u8, s[6..], ')')) {
                s = s[close + 7 ..];
            } else {
                break;
            }
        }
        if (s.len == prev_len) break;
    }
    s = std.mem.trim(u8, s, " \t\r\n");
    if (s.len == 0
        || s[0] == '.'
        || std.mem.indexOfScalar(u8, s, '@') != null
        || std.mem.indexOfScalar(u8, s, '(') != null
        || std.mem.indexOfScalar(u8, s, '{') != null)
    {
        return true;
    }
    if (dot_idx := std.mem.indexOfScalar(u8, s, '.')) {
        const root = std.mem.trim(u8, s[0..dot_idx], " \t\r\n");
        return std.mem.eql(u8, root, "std")
            || cg.globals.contains(root)
            || cg.locals.contains(root)
            || cg.modular_import_map.contains(root);
    }
    if (isPrimTypeIdent(s)
        || std.mem.eql(u8, s, "anytype")
        || std.mem.eql(u8, s, "comptime_int")
        || std.mem.eql(u8, s, "comptime_float"))
    {
        return true;
    }
    return cg.globals.contains(s) || cg.locals.contains(s);
}

pub fn shouldLowerBareDotReturnAsError(
    cg: *Codegen,
    variant: []const u8,
    fn_ok: TypeId,
    fn_err: ErrorType,
): bool {
    let has_known_closed = false;
    switch (fn_err) {
        .Named => |id| {
            if (es_id := cg.error_sets.get(cg.astIdentText(id))) {
                const vids = cg.pool.getIdSlice(cg.pool.getErrorSet(es_id).variants);
                let i: usize = 0;
                while (i < vids.len) : (i += 1) {
                    if (std.mem.eql(u8, cg.astIdentText(cg.pool.getIdent(vids[i])), variant)) return true;
                }
                has_known_closed = true;
            }
        },
        .Union => |range| {
            const ids = cg.pool.getIdSlice(range);
            let all_known = ids.len > 0;
            let i: usize = 0;
            while (i < ids.len) : (i += 1) {
                const sym = cg.astIdentText(cg.pool.getIdent(ids[i]));
                if (es_id := cg.error_sets.get(sym)) {
                    const vids = cg.pool.getIdSlice(cg.pool.getErrorSet(es_id).variants);
                    let vi: usize = 0;
                    while (vi < vids.len) : (vi += 1) {
                        if (std.mem.eql(u8, cg.astIdentText(cg.pool.getIdent(vids[vi])), variant)) return true;
                    }
                } else {
                    all_known = false;
                }
            }
            has_known_closed = all_known;
        },
        else => {},
    }
    if (has_known_closed) return false;

    let ok_ty = fn_ok;
    while (ok_ty != NO_NODE) {
        switch (cg.pool.getType(ok_ty)) {
            .Optional => |inner| { ok_ty = inner; },
            else => break,
        }
    }
    let guard: usize = 0;
    while (ok_ty != NO_NODE && guard < 8) : (guard += 1) {
        switch (cg.pool.getType(ok_ty)) {
            .Ref => |id| {
                if (ta_id := cg.type_aliases.get(cg.astIdentText(id))) {
                    ok_ty = cg.pool.getTypeAlias(ta_id).target_ty;
                    while (ok_ty != NO_NODE) {
                        switch (cg.pool.getType(ok_ty)) {
                            .Optional => |inner| { ok_ty = inner; },
                            else => break,
                        }
                    }
                    continue;
                }
            },
            else => {},
        }
        break;
    }
    if (ok_ty != NO_NODE) {
        switch (cg.pool.getType(ok_ty)) {
            .Ref => |ok_id| {
                const base = splitBeforeGenericOrCall(cg.astIdentText(ok_id));
                const leaf = if (dot := std.mem.lastIndexOfScalar(u8, base, '.')) base[dot + 1 ..] else base;
                const eid_opt = cg.enum_defs.get(base) orelse cg.enum_defs.get(leaf);
                if (eid := eid_opt) {
                    const vids = cg.pool.getIdSlice(cg.pool.getEnum(eid).variants);
                    let i: usize = 0;
                    while (i < vids.len) : (i += 1) {
                        if (std.mem.eql(u8, cg.astIdentText(cg.pool.getEnumVariant(vids[i]).ident), variant)) return false;
                    }
                } else {
                    const cid_opt = cg.class_defs.get(base) orelse cg.class_defs.get(leaf);
                    if (cid := cid_opt) {
                        const fids = cg.pool.getIdSlice(cg.pool.getClass(cid).fields);
                        let i: usize = 0;
                        while (i < fids.len) : (i += 1) {
                            if (std.mem.eql(u8, cg.astIdentText(cg.pool.getField(fids[i]).ident), variant)) return false;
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

pub fn buildRetStmtForFallback(cg: *Codegen, fallback_expr: ExprId): RaiiColError!OwnedBytes {
    let out = OwnedBytes.init(cg.alloc);
    const is_null_fb = fallback_expr != NO_NODE && switch (cg.pool.getExpr(fallback_expr)) {
        .Lit => |l| switch (l) { .Null => true, else => false },
        .Ident => |id| std.mem.eql(u8, cg.astIdentText(id), "null"),
        else => false,
    };

    if (cg.current_fn_ret_ty != NO_NODE) {
        switch (cg.pool.getType(cg.current_fn_ret_ty)) {
            .ResultType => |rt| {
                const is_native = isNativeErrorUnionErr(cg, rt.err_ty)?;
                const ok_is_opt = rt.ok_ty != NO_NODE && switch (cg.pool.getType(rt.ok_ty)) { .Optional => true, else => false };
                const ok_is_void = rt.ok_ty != NO_NODE && switch (cg.pool.getType(rt.ok_ty)) { .Void => true, else => false };
                if (is_native) {
                    if (fallback_expr != NO_NODE) {
                        switch (cg.pool.getExpr(fallback_expr)) {
                            .ErrWrap => |err_inner| {
                                let ev = OwnedBytes.init(cg.alloc);
                                emitErrValue(cg, err_inner, rt.err_ty, &ev)?;
                                out.appendFmt("return {s};", .{ev.asSlice()})?;
                                return out;
                            },
                            .Member => |mid| {
                                const mem = cg.pool.getMemberExpr(mid);
                                if (mem.obj != NO_NODE) {
                                    switch (cg.pool.getExpr(mem.obj)) {
                                        .Ident => |oid| {
                                            if (isErrorSetName(cg, cg.astIdentText(oid))) {
                                                out.appendFmt("return error.{s};", .{cg.astIdentText(mem.prop)})?;
                                                return out;
                                            }
                                        },
                                        else => {},
                                    }
                                }
                            },
                            .EnumInit => |eiid| {
                                const ei = cg.pool.getEnumInit(eiid);
                                const ename = cg.astIdentText(ei.enum_name);
                                const vname = cg.astIdentText(ei.variant_name);
                                if (ename.len == 0 && vname.len > 0 && ei.fields == null && ei.tuple_args == null
                                    && shouldLowerBareDotReturnAsError(cg, vname, rt.ok_ty, rt.err_ty))
                                {
                                    out.appendFmt("return error.{s};", .{vname})?;
                                    return out;
                                }
                            },
                            else => {},
                        }
                    }
                    if (is_null_fb || (fallback_expr == NO_NODE && ok_is_opt)) {
                        if (!ok_is_opt) {
                            cg.reportErrorAt(Span.empty(), "Cannot return 'null' from function whose return type is not optional '?T'")?;
                        }
                        out.appendSlice("return null;")?;
                    } else if (fallback_expr != NO_NODE) {
                        let fc = emitExprToOwned(cg, fallback_expr)?;
                        out.appendFmt("return {s};", .{fc.asSlice()})?;
                    } else {
                        out.appendSlice("return;")?;
                    }
                    return out;
                }
                if (fallback_expr != NO_NODE) {
                    switch (cg.pool.getExpr(fallback_expr)) {
                        .ErrWrap => |err_inner| {
                            let ev = OwnedBytes.init(cg.alloc);
                            emitErrValue(cg, err_inner, rt.err_ty, &ev)?;
                            out.appendFmt("return .{{ .err = {s} }};", .{ev.asSlice()})?;
                            return out;
                        },
                        else => {},
                    }
                }
                if (is_null_fb || (fallback_expr == NO_NODE && ok_is_opt)) {
                    if (!ok_is_opt) {
                        cg.reportErrorAt(Span.empty(), "Cannot return 'null' from function whose return type is not optional '?T'")?;
                    }
                    out.appendSlice("return .{ .ok = null };")?;
                } else if (fallback_expr != NO_NODE) {
                    let fc = emitExprToOwned(cg, fallback_expr)?;
                    out.appendFmt("return .{{ .ok = {s} }};", .{fc.asSlice()})?;
                } else if (ok_is_void) {
                    out.appendSlice("return .{ .ok = {} };")?;
                } else {
                    out.appendSlice("return;")?;
                }
                return out;
            },
            else => {},
        }
    }

    let allows_null = false;
    if (cg.current_fn_ret_ty != NO_NODE) {
        switch (cg.pool.getType(cg.current_fn_ret_ty)) {
            .Optional => { allows_null = true; },
            .ErrorUnion => |inner| {
                allows_null = inner != NO_NODE && switch (cg.pool.getType(inner)) { .Optional => true, else => false };
            },
            else => {},
        }
    }
    if (is_null_fb && !allows_null) {
        cg.reportErrorAt(Span.empty(), "Cannot return 'null' from function whose return type is not optional '?T'")?;
    }
    if (fallback_expr != NO_NODE) {
        let fc = emitExprToOwned(cg, fallback_expr)?;
        out.appendFmt("return {s};", .{fc.asSlice()})?;
    } else {
        out.appendSlice("return;")?;
    }
    return out;
}

pub fn emitErrValue(
    cg: *Codegen,
    err_inner: ExprId,
    target_err_opt: ErrorType?,
    out: *OwnedBytes,
): RaiiColError!void {
    if (err_inner == NO_NODE) {
        out.appendSlice("Err.init(0, \"\")")?;
        return;
    }
    switch (cg.pool.getExpr(err_inner)) {
        .Lit => |l| {
            switch (l) {
                .Str => |sr| {
                    out.appendSlice("Err.init(0, \"")?;
                    escapeZigStringCompat(cg.astStrText(sr), out)?;
                    out.appendSlice("\")")?;
                    return;
                },
                .Int => |c| {
                    out.appendFmt("Err.init({d}, \"\")", .{c})?;
                    return;
                },
                else => {},
            }
        },
        .EnumInit => |eiid| {
            const ei = cg.pool.getEnumInit(eiid);
            if (cg.astIdentText(ei.enum_name).len == 0) {
                if (dst_err := target_err_opt) {
                    let dst_zig = OwnedBytes.init(cg.alloc);
                    mapErrorType(cg, dst_err, &dst_zig)?;
                    const ds = dst_zig.asSlice();
                    const vname = cg.astIdentText(ei.variant_name);
                    if (cg.error_sets.contains(ds) || std.mem.eql(u8, ds, "anyerror")) {
                        out.appendFmt("error.{s}", .{vname})?;
                        return;
                    }
                    if (ei.fields == null && ei.tuple_args == null) {
                        out.appendFmt("@as({s}, .{s})", .{ ds, vname })?;
                        return;
                    }
                    let val_expr = emitExprToOwned(cg, err_inner)?;
                    if (std.mem.startsWith(u8, val_expr.asSlice(), ".{")) {
                        out.appendFmt("{s}{s}", .{ ds, val_expr.asSlice()[1..] })?;
                    } else {
                        out.appendFmt("cp_convert_err({s}, {s})", .{ ds, val_expr.asSlice() })?;
                    }
                    return;
                }
                let val_expr = emitExprToOwned(cg, err_inner)?;
                out.appendSlice(val_expr.asSlice())?;
                return;
            }
        },
        .Ident => |id| {
            const sym = cg.astIdentText(id);
            if (!cg.locals.contains(sym)
                && !cg.var_types.contains(sym)
                && !isClassField(cg, sym)
                && !isStaticClassField(cg, sym))
            {
                if (dst_err := target_err_opt) {
                    let dst_zig = OwnedBytes.init(cg.alloc);
                    mapErrorType(cg, dst_err, &dst_zig)?;
                    const ds = dst_zig.asSlice();
                    if (cg.error_sets.contains(ds) || std.mem.eql(u8, ds, "anyerror")) {
                        out.appendFmt("error.{s}", .{sym})?;
                    } else {
                        out.appendFmt("@as({s}, .{s})", .{ ds, sym })?;
                    }
                } else {
                    out.appendFmt(".{s}", .{sym})?;
                }
                return;
            }
            const vty = cg.var_types.get(sym) orelse NO_NODE;
            if (vty != NO_NODE) {
                switch (cg.pool.getType(vty)) {
                    .Ref => |src_id| {
                        if (dst_err := target_err_opt) {
                            * = verifyErrorTypeCompatibility(cg, ErrorType{ Named: src_id }, dst_err)?;
                        }
                    },
                    .BoxDyn => |tr_id| {
                        if (dst_err := target_err_opt) {
                            * = verifyErrorTypeCompatibility(cg, ErrorType{ BoxDyn: tr_id }, dst_err)?;
                        }
                        let gen = emitExprToOwned(cg, err_inner)?;
                        const sym_fresh = cg.astIdentText(id);
                        cg.markMoved(sym_fresh)?;
                        if (!cg.is_state_machine) {
                            out.appendFmt("(blk_emv: {{ __{s}_moved = true; break :blk_emv {s}; }})", .{ sym_fresh, gen.asSlice() })?;
                        } else {
                            out.appendSlice(gen.asSlice())?;
                        }
                        return;
                    },
                    else => {},
                }
            }
        },
        .Member => |mid| {
            const mem = cg.pool.getMemberExpr(mid);
            if (mem.obj != NO_NODE) {
                switch (cg.pool.getExpr(mem.obj)) {
                    .Ident => |oid| {
                        const osym = cg.astIdentText(oid);
                        if (cg.enum_defs.contains(osym) || cg.error_sets.contains(osym)) {
                            const psym = cg.astIdentText(mem.prop);
                            if (dst_err := target_err_opt) {
                                * = verifyErrorTypeCompatibility(cg, ErrorType{ Named: oid }, dst_err)?;
                                let dst_zig = OwnedBytes.init(cg.alloc);
                                mapErrorType(cg, dst_err, &dst_zig)?;
                                out.appendFmt("cp_convert_err({s}, {s}.{s})", .{ dst_zig.asSlice(), osym, psym })?;
                            } else {
                                out.appendFmt("{s}.{s}", .{ osym, psym })?;
                            }
                            return;
                        }
                    },
                    else => {},
                }
            }
        },
        .Call => |call| {
            if (call.callee != NO_NODE) {
                switch (cg.pool.getExpr(call.callee)) {
                    .Member => |mid| {
                        const mem = cg.pool.getMemberExpr(mid);
                        if (mem.obj != NO_NODE) {
                            switch (cg.pool.getExpr(mem.obj)) {
                                .Ident => |oid| {
                                    if (cg.enum_defs.contains(cg.astIdentText(oid))) {
                                        if (dst_err := target_err_opt) {
                                            * = verifyErrorTypeCompatibility(cg, ErrorType{ Named: oid }, dst_err)?;
                                            let dst_zig = OwnedBytes.init(cg.alloc);
                                            mapErrorType(cg, dst_err, &dst_zig)?;
                                            let raw = emitExprToOwned(cg, err_inner)?;
                                            out.appendFmt("cp_convert_err({s}, {s})", .{ dst_zig.asSlice(), raw.asSlice() })?;
                                            return;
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
        .BoxNew => {
            const old_box = cg.expected_box_trait;
            if (dst_err := target_err_opt) {
                switch (dst_err) {
                    .BoxDyn => |tr_id| {
                        cg.expected_box_trait = cg.internStr(cg.astIdentText(tr_id))?;
                    },
                    else => {},
                }
            }
            let raw = emitExprToOwned(cg, err_inner)?;
            cg.expected_box_trait = old_box;
            out.appendSlice(raw.asSlice())?;
            return;
        },
        else => {},
    }

    let raw = emitExprToOwned(cg, err_inner)?;
    if (dst_err := target_err_opt) {
        let dst_zig = OwnedBytes.init(cg.alloc);
        mapErrorType(cg, dst_err, &dst_zig)?;
        out.appendFmt("cp_convert_err({s}, {s})", .{ dst_zig.asSlice(), raw.asSlice() })?;
    } else {
        out.appendSlice(raw.asSlice())?;
    }
}

pub fn emitExprErrorFlow(
    cg: *Codegen,
    expr_id: ExprId,
    out: *OwnedBytes,
): RaiiColError!void {
    if (expr_id == NO_NODE) {
        out.appendByte('0')?;
        return;
    }
    switch (cg.pool.getExpr(expr_id)) {
        .Question => |inner| emitQuestionExpr(cg, inner, out)?,
        .QuestionFallback => |qf| emitQuestionFallbackExpr(cg, qf.expr, qf.fallback, qf.is_return_fallback, out)?,
        .NullCoalesce => |nc| emitNullCoalesceExpr(cg, nc.left, nc.right, out)?,
        .Catch => |cid| emitCatchExpr(cg, cid, out)?,
        .ErrWrap => |inner| emitErrValue(cg, inner, null, out)?,
        .BoxNew => |inner| emitBoxNewExpr(cg, inner, out)?,
        .Downcast => |dcid| emitDowncastExpr(cg, expr_id, dcid, out)?,
        .EnumInit => |eiid| emitEnumInitExpr(cg, eiid, out)?,
        else => out.appendByte('0')?,
    }
}

fn emitQuestionExpr(cg: *Codegen, inner: ExprId, out: *OwnedBytes): RaiiColError!void {
    if (cg.in_container_const || cg.in_type_expr_ctx || isTypeExpr(cg, inner)) {
        const saved = cg.in_type_expr_ctx;
        cg.in_type_expr_ctx = true;
        let exp = emitExprToOwned(cg, inner)?;
        cg.in_type_expr_ctx = saved;
        out.appendFmt("?{s}", .{exp.asSlice()})?;
        return;
    }
    const old_try = cg.in_try_region;
    cg.in_try_region = false;
    const inner_ty = inferCpType(cg, inner)?;
    let exp = emitExprToOwned(cg, inner)?;
    cg.in_try_region = old_try;

    if (cg.is_lib_mode && !cg.has_try_catch_target) {
        out.appendFmt("try {s}", .{exp.asSlice()})?;
        return;
    }

    const id = cg.nextLambda();
    if (inner_ty != NO_NODE) {
        switch (cg.pool.getType(inner_ty)) {
            .ResultType => |rt| {
                const is_inner_native = isNativeErrorUnionErr(cg, rt.err_ty)?;
                let is_fn_native = false;
                if (cg.current_fn_ret_ty != NO_NODE) {
                    switch (cg.pool.getType(cg.current_fn_ret_ty)) {
                        .ResultType => |frt| { is_fn_native = isNativeErrorUnionErr(cg, frt.err_ty)?; },
                        .ErrorUnion => { is_fn_native = true; },
                        else => {},
                    }
                }
                let err_stmt = OwnedBytes.init(cg.alloc);
                if (cg.has_try_catch_target) {
                    const tgt = cg.try_catch_target;
                    * = verifyErrorTypeCompatibility(cg, rt.err_ty, tgt.err_ty)?;
                    let tgt_zig = OwnedBytes.init(cg.alloc);
                    mapErrorType(cg, tgt.err_ty, &tgt_zig)?;
                    err_stmt.appendFmt(
                        "const __e_{d} = cp_unwrap_err_val(__r_{d}); {s} = cp_convert_err({s}, __e_{d}); {s} = true; break :{s};",
                        .{
                            id, id, cg.strSlice(tgt.err_var), tgt_zig.asSlice(), id,
                            cg.strSlice(tgt.ok_var), cg.strSlice(tgt.blk_label),
                        },
                    )?;
                } else if (cg.current_fn_ret_ty != NO_NODE
                    && switch (cg.pool.getType(cg.current_fn_ret_ty)) { .ResultType => true, else => false })
                {
                    const frt = switch (cg.pool.getType(cg.current_fn_ret_ty)) {
                        .ResultType => |r| r,
                        else => unreachable,
                    };
                    * = verifyErrorTypeCompatibility(cg, rt.err_ty, frt.err_ty)?;
                    let tgt_zig = OwnedBytes.init(cg.alloc);
                    mapErrorType(cg, frt.err_ty, &tgt_zig)?;
                    if (is_inner_native && is_fn_native) {
                        let src_zig = OwnedBytes.init(cg.alloc);
                        mapErrorType(cg, rt.err_ty, &src_zig)?;
                        if (std.mem.eql(u8, src_zig.asSlice(), tgt_zig.asSlice())
                            || std.mem.eql(u8, tgt_zig.asSlice(), "anyerror"))
                        {
                            out.appendFmt("(try {s})", .{exp.asSlice()})?;
                            return;
                        }
                    }
                    if (is_fn_native) {
                        err_stmt.appendFmt(
                            "const __e_{d} = cp_unwrap_err_val(__r_{d}); return cp_convert_err({s}, __e_{d});",
                            .{ id, id, tgt_zig.asSlice(), id },
                        )?;
                    } else {
                        err_stmt.appendFmt(
                            "const __e_{d} = cp_unwrap_err_val(__r_{d}); return .{{ .err = cp_convert_err({s}, __e_{d}) }};",
                            .{ id, id, tgt_zig.asSlice(), id },
                        )?;
                    }
                } else if (is_fn_native) {
                    if (is_inner_native) {
                        out.appendFmt("(try {s})", .{exp.asSlice()})?;
                        return;
                    }
                    err_stmt.appendFmt("const __e_{d} = cp_unwrap_err_val(__r_{d}); return __e_{d};", .{ id, id, id })?;
                } else {
                    cg.reportErrorAt(Span.empty(), "Operator '?' cannot be used on '!Error' expression inside a function that does not return '!Error'")?;
                    out.appendFmt("try {s}", .{exp.asSlice()})?;
                    return;
                }
                out.appendFmt(
                    "(blk_q_{d}: {{ const __r_{d} = {s}; if (cp_is_result_ok(__r_{d})) {{ break :blk_q_{d} cp_unwrap_result_ok(__r_{d}); }} {s} }})",
                    .{ id, id, exp.asSlice(), id, id, id, err_stmt.asSlice() },
                )?;
                return;
            },
            .Optional => {
                let is_ambig_call = false;
                if (!cg.ambiguous_class_names.isEmpty() && inner != NO_NODE) {
                    switch (cg.pool.getExpr(inner)) {
                        .Call => |c| {
                            if (c.callee != NO_NODE) {
                                switch (cg.pool.getExpr(c.callee)) {
                                    .Member => |mid| {
                                        const m = cg.pool.getMemberExpr(mid);
                                        if (m.obj != NO_NODE) {
                                            switch (cg.pool.getExpr(m.obj)) {
                                                .Ident => |oid| {
                                                    is_ambig_call = cg.ambiguous_class_names.contains(cg.astIdentText(oid));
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
                let null_ret: []const u8 = "";
                if (cg.current_fn_ret_ty != NO_NODE) {
                    switch (cg.pool.getType(cg.current_fn_ret_ty)) {
                        .ResultType => |frt| {
                            const ok_opt = frt.ok_ty != NO_NODE && switch (cg.pool.getType(frt.ok_ty)) { .Optional => true, else => false };
                            if (ok_opt) {
                                null_ret = if (isNativeErrorUnionErr(cg, frt.err_ty)?) "return null;" else "return .{ .ok = null };";
                            } else if (is_ambig_call) {
                                out.appendFmt("try {s}", .{exp.asSlice()})?;
                                return;
                            }
                        },
                        .ErrorUnion => |ok_ty| {
                            const ok_opt = ok_ty != NO_NODE && switch (cg.pool.getType(ok_ty)) { .Optional => true, else => false };
                            if (ok_opt) {
                                null_ret = "return null;";
                            } else if (is_ambig_call) {
                                out.appendFmt("try {s}", .{exp.asSlice()})?;
                                return;
                            }
                        },
                        .Optional => {
                            null_ret = "return null;";
                        },
                        else => {},
                    }
                }
                if (null_ret.len == 0) {
                    cg.reportErrorAt(Span.empty(), "Operator '?' cannot bubble 'null' from '?T' inside a function that does not return an optional '?U' type")?;
                    null_ret = "return null;";
                }
                out.appendFmt(
                    "(blk_q_{d}: {{ const __v_{d} = {s}; if (__v_{d} == null) {s} break :blk_q_{d} __v_{d}.?; }})",
                    .{ id, id, exp.asSlice(), id, null_ret, id, id },
                )?;
                return;
            },
            else => {},
        }
    }
    out.appendFmt("try {s}", .{exp.asSlice()})?;
}

fn emitQuestionFallbackExpr(
    cg: *Codegen,
    inner: ExprId,
    fallback: ExprId,
    is_return_fallback: bool,
    out: *OwnedBytes,
): RaiiColError!void {
    const old_try = cg.in_try_region;
    cg.in_try_region = false;
    const inner_ty = inferCpType(cg, inner)?;
    let exp_buf = emitExprToOwned(cg, inner)?;
    cg.in_try_region = old_try;
    const exp = exp_buf.asSlice();
    const id = cg.nextLambda();

    const is_inner_opt = inner_ty != NO_NODE && switch (cg.pool.getType(inner_ty)) { .Optional => true, else => false };
    const is_inner_err_opt = inner_ty != NO_NODE && switch (cg.pool.getType(inner_ty)) {
        .ResultType => |rt| rt.ok_ty != NO_NODE && switch (cg.pool.getType(rt.ok_ty)) { .Optional => true, else => false },
        .ErrorUnion => |ok| ok != NO_NODE && switch (cg.pool.getType(ok)) { .Optional => true, else => false },
        else => false,
    };

    const fb_is_return = fallback != NO_NODE && switch (cg.pool.getExpr(fallback)) { .Return => true, else => false };
    const fb_is_continue = fallback != NO_NODE && switch (cg.pool.getExpr(fallback)) { .Continue => true, else => false };
    const fb_is_break = fallback != NO_NODE && switch (cg.pool.getExpr(fallback)) { .Break => true, else => false };

    if (is_return_fallback || fb_is_return) {
        const ret_inner = if (fb_is_return)
            switch (cg.pool.getExpr(fallback)) { .Return => |r| r.value, else => fallback }
        else
            fallback;
        let ret_stmt = buildRetStmtForFallback(cg, ret_inner)?;
        if (cg.is_lib_mode) {
            if (is_inner_err_opt) {
                out.appendFmt("((({s}) catch {{ {s} }}) orelse {{ {s} }})", .{ exp, ret_stmt.asSlice(), ret_stmt.asSlice() })?;
            } else if (is_inner_opt) {
                out.appendFmt("(({s}) orelse {{ {s} }})", .{ exp, ret_stmt.asSlice() })?;
            } else {
                out.appendFmt("(({s}) catch {{ {s} }})", .{ exp, ret_stmt.asSlice() })?;
            }
        } else {
            out.appendFmt(
                "(blk_qf_{d}: {{ const __r_{d} = {s}; if (cp_has_ok_val(__r_{d})) break :blk_qf_{d} cp_unwrap_ok_val(__r_{d}); {s} }})",
                .{ id, id, exp, id, id, id, ret_stmt.asSlice() },
            )?;
        }
    } else if (fb_is_continue) {
        if (cg.is_lib_mode) {
            if (is_inner_err_opt) {
                out.appendFmt("((({s}) catch continue) orelse continue)", .{exp})?;
            } else if (is_inner_opt) {
                out.appendFmt("(({s}) orelse continue)", .{exp})?;
            } else {
                out.appendFmt("(({s}) catch continue)", .{exp})?;
            }
        } else {
            out.appendFmt(
                "(blk_qf_{d}: {{ const __r_{d} = {s}; if (cp_has_ok_val(__r_{d})) break :blk_qf_{d} cp_unwrap_ok_val(__r_{d}); continue; }})",
                .{ id, id, exp, id, id, id },
            )?;
        }
    } else if (fb_is_break) {
        const bval = switch (cg.pool.getExpr(fallback)) { .Break => |b| b.value, else => NO_NODE };
        let brk = OwnedBytes.init(cg.alloc);
        if (bval != NO_NODE) {
            let vc = emitExprToOwned(cg, bval)?;
            brk.appendFmt("break {s}", .{vc.asSlice()})?;
        } else {
            brk.appendSlice("break")?;
        }
        if (cg.is_lib_mode) {
            if (is_inner_err_opt) {
                out.appendFmt("((({s}) catch {s}) orelse {s})", .{ exp, brk.asSlice(), brk.asSlice() })?;
            } else if (is_inner_opt) {
                out.appendFmt("(({s}) orelse {s})", .{ exp, brk.asSlice() })?;
            } else {
                out.appendFmt("(({s}) catch {s})", .{ exp, brk.asSlice() })?;
            }
        } else {
            out.appendFmt(
                "(blk_qf_{d}: {{ const __r_{d} = {s}; if (cp_has_ok_val(__r_{d})) break :blk_qf_{d} cp_unwrap_ok_val(__r_{d}); {s}; }})",
                .{ id, id, exp, id, id, id, brk.asSlice() },
            )?;
        }
    } else {
        let raw_fb = emitExprToOwned(cg, fallback)?;
        let fb_buf = OwnedBytes.init(cg.alloc);
        const is_str_lit = fallback != NO_NODE && switch (cg.pool.getExpr(fallback)) {
            .Lit => |l| switch (l) { .Str => true, else => false },
            else => false,
        };
        if (is_str_lit && !isSentinelStrType(cg, inner_ty)) {
            fb_buf.appendFmt("@as([]const u8, {s})", .{raw_fb.asSlice()})?;
        } else {
            fb_buf.appendSlice(raw_fb.asSlice())?;
        }
        const fb_c = fb_buf.asSlice();
        if (cg.is_lib_mode) {
            if (is_inner_err_opt) {
                out.appendFmt("((({s}) catch {s}) orelse {s})", .{ exp, fb_c, fb_c })?;
            } else if (is_inner_opt) {
                out.appendFmt("(({s}) orelse {s})", .{ exp, fb_c })?;
            } else {
                out.appendFmt("(({s}) catch {s})", .{ exp, fb_c })?;
            }
        } else {
            out.appendFmt(
                "(blk_qf_{d}: {{ const __r_{d} = {s}; if (cp_has_ok_val(__r_{d})) break :blk_qf_{d} cp_unwrap_ok_val(__r_{d}); break :blk_qf_{d} cp_val({s}); }})",
                .{ id, id, exp, id, id, id, id, fb_c },
            )?;
        }
    }
}

fn emitNullCoalesceExpr(
    cg: *Codegen,
    left: ExprId,
    right: ExprId,
    out: *OwnedBytes,
): RaiiColError!void {
    const old_try = cg.in_try_region;
    cg.in_try_region = false;
    const l_ty = inferCpType(cg, left)?;
    if (l_ty != NO_NODE) {
        switch (cg.pool.getType(l_ty)) {
            .ResultType, .ErrorUnion => {
                cg.reportErrorAt(Span.empty(), "Operator '??' can only be used on optional '?T' for null coalescing; for '!Error' types use '? default' or 'catch'")?;
            },
            else => {},
        }
    }
    let l_code_buf = emitExprToOwned(cg, left)?;
    cg.in_try_region = old_try;
    const l_code = l_code_buf.asSlice();

    if (right != NO_NODE) {
        switch (cg.pool.getExpr(right)) {
            .Continue => {
                out.appendFmt("(({s}) orelse continue)", .{l_code})?;
                return;
            },
            .LabeledContinue => |lcid| {
                const lc = cg.pool.getLabeledContinue(lcid);
                out.appendFmt("(({s}) orelse continue :{s})", .{ l_code, cg.astIdentText(lc.label) })?;
                return;
            },
            .Break => |sb| {
                if (sb.value != NO_NODE) {
                    let vc = emitExprToOwned(cg, sb.value)?;
                    out.appendFmt("(({s}) orelse break {s})", .{ l_code, vc.asSlice() })?;
                } else {
                    out.appendFmt("(({s}) orelse break)", .{l_code})?;
                }
                return;
            },
            .LabeledBreak => |lbid| {
                const lb = cg.pool.getLabeledBreak(lbid);
                if (lb.value != NO_NODE) {
                    let vc = emitExprToOwned(cg, lb.value)?;
                    out.appendFmt("(({s}) orelse break :{s} {s})", .{ l_code, cg.astIdentText(lb.label), vc.asSlice() })?;
                } else {
                    out.appendFmt("(({s}) orelse break :{s})", .{ l_code, cg.astIdentText(lb.label) })?;
                }
                return;
            },
            .Return => |sr| {
                let ret_stmt = buildRetStmtForFallback(cg, sr.value)?;
                out.appendFmt("(({s}) orelse {{ {s} }})", .{ l_code, ret_stmt.asSlice() })?;
                return;
            },
            .LabeledBlock => |lbid| {
                const lb = cg.pool.getLabeledBlock(lbid);
                if (lb.label == null) {
                    const case_start = cg.current_case_content.content.len;
                    const case_nl = cg.current_case_content.newline_count;
                    const sids = cg.pool.getIdSlice(lb.block.body);
                    let i: usize = 0;
                    while (i < sids.len) : (i += 1) {
                        emitStmt(cg, sids[i])?;
                    }
                    const trimmed = std.mem.trimEnd(u8, cg.current_case_content.asSlice()[case_start..], " \t\r\n");
                    out.appendFmt("(({s}) orelse {{\n{s}\n}})", .{ l_code, trimmed })?;
                    cg.current_case_content.content.truncate(case_start);
                    cg.current_case_content.newline_count = case_nl;
                    return;
                }
            },
            else => {},
        }
    }

    let raw_r = emitExprToOwned(cg, right)?;
    let r_buf = OwnedBytes.init(cg.alloc);
    const r_is_str_lit = right != NO_NODE && switch (cg.pool.getExpr(right)) {
        .Lit => |l| switch (l) { .Str => true, else => false },
        else => false,
    };
    if (r_is_str_lit && !isSentinelStrType(cg, l_ty)) {
        r_buf.appendFmt("@as([]const u8, {s})", .{raw_r.asSlice()})?;
    } else {
        r_buf.appendSlice(raw_r.asSlice())?;
    }
    const r_trimmed = std.mem.trim(u8, r_buf.asSlice(), " \t\r\n");
    const is_noreturn = std.mem.eql(u8, r_trimmed, "unreachable")
        || std.mem.startsWith(u8, r_trimmed, "@panic(")
        || std.mem.startsWith(u8, r_trimmed, "@compileError(");
    if (cg.is_lib_mode) {
        if (std.mem.eql(u8, r_trimmed, "unreachable")) {
            out.appendFmt("(({s}) orelse unreachable)", .{l_code})?;
        } else {
            out.appendFmt("(({s}) orelse ({s}))", .{ l_code, r_buf.asSlice() })?;
        }
    } else if (is_noreturn) {
        const id = cg.nextLambda();
        out.appendFmt(
            "(blk_nc_{d}: {{ const __nc_l_{d} = ({s}); if (comptime @typeInfo(@TypeOf(__nc_l_{d})) == .optional) {{ break :blk_nc_{d} (__nc_l_{d} orelse {s}); }} else if (comptime @typeInfo(@TypeOf(__nc_l_{d})) == .null) {{ {s}; }} else {{ break :blk_nc_{d} __nc_l_{d}; }} }})",
            .{ id, id, l_code, id, id, id, r_trimmed, id, r_trimmed, id, id },
        )?;
    } else {
        const id = cg.nextLambda();
        out.appendFmt(
            "(blk_nc_{d}: {{ const __nc_l_{d} = ({s}); if (comptime @typeInfo(@TypeOf(__nc_l_{d})) == .optional) {{ break :blk_nc_{d} __nc_l_{d} orelse ({s}); }} else if (comptime @typeInfo(@TypeOf(__nc_l_{d})) == .null) {{ break :blk_nc_{d} ({s}); }} else {{ break :blk_nc_{d} __nc_l_{d}; }} }})",
            .{ id, id, l_code, id, id, id, r_buf.asSlice(), id, id, r_buf.asSlice(), id, id },
        )?;
    }
}

pub fn isControlFlowSnippet(ec: []const u8): bool {
    return std.mem.eql(u8, ec, "unreachable")
        || std.mem.startsWith(u8, ec, "@panic")
        || std.mem.startsWith(u8, ec, "@compileError")
        || std.mem.startsWith(u8, ec, "break")
        || std.mem.startsWith(u8, ec, "return")
        || std.mem.startsWith(u8, ec, "continue");
}

pub fn isNoreturnCatchExpr(cg: *Codegen, e: ExprId, ec: []const u8): bool {
    const t = std.mem.trim(u8, ec, " \t\r\n");
    if (isControlFlowSnippet(t)
        || std.mem.startsWith(u8, t, "cp_panic(")
        || std.mem.startsWith(u8, t, "Global.exit(")
        || std.mem.startsWith(u8, t, "bun.Global.exit(")
        || std.mem.startsWith(u8, t, "std.process.exit(")
        || std.mem.startsWith(u8, t, "std.posix.exit(")
        || std.mem.startsWith(u8, t, "std.debug.panic("))
    {
        return true;
    }
    if (e != NO_NODE) {
        const cp_ty = inferCpType(cg, e) catch NO_NODE;
        if (cp_ty != NO_NODE) {
            const is_never = switch (cg.pool.getType(cp_ty)) {
                .Ref => |rid| std.mem.eql(u8, cg.astIdentText(rid), "noreturn")
                    || std.mem.eql(u8, cg.astIdentText(rid), "never"),
                else => false,
            };
            if (is_never) return true;
        }
    }
    return false;
}

fn emitCatchTailExpr(
    cg: *Codegen,
    e: ExprId,
    blk_label: []const u8,
    payload_cp_ty: TypeId,
    has_target_ty: bool,
    target_payload_ty: []const u8,
    in_scope: bool,
    out: *OwnedBytes,
): RaiiColError!void {
    let ec_buf = OwnedBytes.init(cg.alloc);
    if (payload_cp_ty != NO_NODE) {
        if (!emitExprWithExpectedTuple(cg, e, payload_cp_ty, &ec_buf)?
            && !emitExprWithExpectedFixedArray(cg, e, payload_cp_ty, &ec_buf)?)
        {
            let raw = emitExprToOwned(cg, e)?;
            ec_buf.appendSlice(raw.asSlice())?;
        }
    } else {
        let raw = emitExprToOwned(cg, e)?;
        ec_buf.appendSlice(raw.asSlice())?;
    }
    const ec = ec_buf.asSlice();
    if (isNoreturnCatchExpr(cg, e, ec)) {
        out.appendFmt("{s};", .{ec})?;
    } else if (std.mem.eql(u8, ec, "null") || std.mem.eql(u8, ec, "undefined")) {
        out.appendFmt("break :{s} {s};", .{ blk_label, ec })?;
    } else if (has_target_ty) {
        const is_str_lit = e != NO_NODE && switch (cg.pool.getExpr(e)) {
            .Lit => |l| switch (l) { .Str => true, else => false },
            else => false,
        };
        if (std.mem.eql(u8, target_payload_ty, "[]u8") && is_str_lit) {
            out.appendFmt("break :{s} @constCast(@as([]const u8, {s}));", .{ blk_label, ec })?;
        } else if (in_scope) {
            out.appendFmt("break :{s} @as({s}, {s});", .{ blk_label, target_payload_ty, ec })?;
        } else {
            out.appendFmt("break :{s} {s};", .{ blk_label, ec })?;
        }
    } else {
        out.appendFmt("break :{s} {s};", .{ blk_label, ec })?;
    }
}

fn emitCatchExpr(cg: *Codegen, cid: u32, out: *OwnedBytes): RaiiColError!void {
    const ce = cg.pool.getCatchExpr(cid);
    const old_try = cg.in_try_region;
    cg.in_try_region = false;
    const inner_ty = inferCpType(cg, ce.expr)?;
    let exp_buf = emitExprToOwned(cg, ce.expr)?;
    cg.in_try_region = old_try;
    const exp = exp_buf.asSlice();
    const id = cg.nextLambda();

    let blk_buf = OwnedBytes.init(cg.alloc);
    blk_buf.appendFmt("blk_catch_{d}", .{id})?;
    const blk_label = blk_buf.asSlice();

    cg.pushScope()?;
    let err_bind = OwnedBytes.init(cg.alloc);
    let err_sym_tracked: []const u8 = "";
    let err_is_underscore = false;
    if (eid := ce.err_ident) {
        const esym = cg.astIdentText(eid);
        err_sym_tracked = esym;
        cg.block_locals.put(esym, 1)?;
        if (std.mem.eql(u8, esym, "_")) {
            err_is_underscore = true;
            err_bind.appendByte('_')?;
        } else {
            let bn = cg.bindLocalZigName(esym)?;
            err_bind.appendSlice(bn.asSlice())?;
        }
        if (inner_ty != NO_NODE && switch (cg.pool.getType(inner_ty)) { .ResultType => true, else => false }) {
            const rt = switch (cg.pool.getType(inner_ty)) { .ResultType => |r| r, else => unreachable };
            const e_cp = errorTypeToCpType(cg, rt.err_ty)?;
            cg.setVarType(esym, e_cp)?;
            let ez = OwnedBytes.init(cg.alloc);
            mapErrorType(cg, rt.err_ty, &ez)?;
            cg.setLocalZigType(esym, ez.asSlice())?;
        } else {
            cg.setLocalZigType(esym, "anyerror")?;
        }
    } else {
        err_bind.appendFmt("__ce_{d}", .{id})?;
    }

    let payload_cp_ty: TypeId = NO_NODE;
    let is_native_err = true;
    if (inner_ty != NO_NODE) {
        switch (cg.pool.getType(inner_ty)) {
            .ErrorUnion => |t| { payload_cp_ty = t; },
            .ResultType => |rt| {
                payload_cp_ty = rt.ok_ty;
                is_native_err = isNativeErrorUnionErr(cg, rt.err_ty)?;
            },
            else => {},
        }
    }
    let target_payload_buf = OwnedBytes.init(cg.alloc);
    const has_target_ty = payload_cp_ty != NO_NODE;
    if (has_target_ty) {
        let mapped = mapTypeToOwned(cg, payload_cp_ty)?;
        target_payload_buf.appendSlice(mapped.asSlice())?;
    }
    const target_payload_ty = target_payload_buf.asSlice();
    const in_scope = has_target_ty && isZigTypeIdentInScope(cg, target_payload_ty);

    const old_arr_elem = cg.expected_array_elem_type;
    const old_fixed_arr = cg.expected_fixed_array;
    if (payload_cp_ty != NO_NODE) {
        const fel = fixedOrVecElemType(cg, payload_cp_ty)?;
        if (fel != NO_NODE) {
            cg.expected_array_elem_type = fel;
            cg.expected_fixed_array = switch (cg.pool.getType(payload_cp_ty)) {
                .FixedArray => true,
                else => false,
            };
        }
    }
    defer {
        cg.expected_array_elem_type = old_arr_elem;
        cg.expected_fixed_array = old_fixed_arr;
    }

    let catch_arm = OwnedBytes.init(cg.alloc);
    if (ce.body != NO_NODE) {
        switch (cg.pool.getStmt(ce.body)) {
            .Expr => |e| {
                const is_assign = e != NO_NODE && switch (cg.pool.getExpr(e)) {
                    .Bin => |b| b.op == BinaryOp.Assign,
                    else => false,
                };
                if (is_assign) {
                    const case_start = cg.current_case_content.content.len;
                    const case_nl = cg.current_case_content.newline_count;
                    emitStmt(cg, ce.body)?;
                    const def_val: []const u8 = if (has_target_ty)
                        if (std.mem.eql(u8, target_payload_ty, "bool")) "false"
                        else if (std.mem.eql(u8, target_payload_ty, "void")) "{}"
                        else if (target_payload_ty.len > 0 && target_payload_ty[0] == '?') "null"
                        else "undefined"
                    else "{}";
                    let brk = OwnedBytes.init(cg.alloc);
                    if (std.mem.eql(u8, def_val, "null") || std.mem.eql(u8, def_val, "undefined") || !has_target_ty || !in_scope) {
                        brk.appendFmt("break :{s} {s};", .{ blk_label, def_val })?;
                    } else {
                        brk.appendFmt("break :{s} @as({s}, {s});", .{ blk_label, target_payload_ty, def_val })?;
                    }
                    cg.writeToCase(brk.asSlice())?;
                    catch_arm.appendSlice(std.mem.trim(u8, cg.current_case_content.asSlice()[case_start..], " \t\r\n"))?;
                    cg.current_case_content.content.truncate(case_start);
                    cg.current_case_content.newline_count = case_nl;
                } else {
                    emitCatchTailExpr(cg, e, blk_label, payload_cp_ty, has_target_ty, target_payload_ty, in_scope, &catch_arm)?;
                }
            },
            .Block => |b| emitCatchBlockArm(cg, b.body, blk_label, payload_cp_ty, has_target_ty, target_payload_ty, in_scope, &catch_arm)?,
            .UnsafeBlock => |b| emitCatchBlockArm(cg, b.body, blk_label, payload_cp_ty, has_target_ty, target_payload_ty, in_scope, &catch_arm)?,
            .ArenaBlock => |b| emitCatchBlockArm(cg, b.body, blk_label, payload_cp_ty, has_target_ty, target_payload_ty, in_scope, &catch_arm)?,
            else => {
                const case_start = cg.current_case_content.content.len;
                const case_nl = cg.current_case_content.newline_count;
                emitStmt(cg, ce.body)?;
                catch_arm.appendSlice(std.mem.trim(u8, cg.current_case_content.asSlice()[case_start..], " \t\r\n"))?;
                cg.current_case_content.content.truncate(case_start);
                cg.current_case_content.newline_count = case_nl;
            },
        }
    }

    if (err_sym_tracked.len > 0) * = cg.block_locals.remove(err_sym_tracked);
    cg.popScope();

    let err_suppress = OwnedBytes.init(cg.alloc);
    if (!std.mem.eql(u8, err_bind.asSlice(), "_")) {
        err_suppress.appendFmt("_ = &{s}; ", .{err_bind.asSlice()})?;
    }

    if (is_native_err) {
        if (std.mem.eql(u8, catch_arm.asSlice(), "unreachable;") && ce.err_ident == null) {
            out.appendFmt("(({s}) catch unreachable)", .{exp})?;
            return;
        }
        let null_brk = OwnedBytes.init(cg.alloc);
        null_brk.appendFmt("break :{s} null;", .{blk_label})?;
        if (std.mem.eql(u8, catch_arm.asSlice(), null_brk.asSlice()) && ce.err_ident == null) {
            out.appendFmt("(({s}) catch null)", .{exp})?;
            return;
        }
        if (err_is_underscore) {
            out.appendFmt("({s}: {{ break :{s} (({s}) catch {{ {s} }}); }})", .{ blk_label, blk_label, exp, catch_arm.asSlice() })?;
            return;
        }
        out.appendFmt(
            "({s}: {{ break :{s} (({s}) catch |{s}| {{ {s}{s} }}); }})",
            .{ blk_label, blk_label, exp, err_bind.asSlice(), err_suppress.asSlice(), catch_arm.asSlice() },
        )?;
        return;
    }

    out.appendFmt(
        "({s}: {{ const __r_{d} = {s}; if (comptime is_cp_result(@TypeOf(__r_{d}))) {{ switch (__r_{d}) {{ .ok => |__v_{d}| break :{s} __v_{d}, .err => |{s}| {{ {s}{s} }} }} }} else {{ break :{s} (__r_{d} catch |{s}| {{ {s}{s} }}); }} }})",
        .{
            blk_label, id, exp, id, id, id, blk_label, id, err_bind.asSlice(),
            err_suppress.asSlice(), catch_arm.asSlice(), blk_label, id, err_bind.asSlice(),
            err_suppress.asSlice(), catch_arm.asSlice(),
        },
    )?;
}

fn emitCatchBlockArm(
    cg: *Codegen,
    body_range: IdRange,
    blk_label: []const u8,
    payload_cp_ty: TypeId,
    has_target_ty: bool,
    target_payload_ty: []const u8,
    in_scope: bool,
    out: *OwnedBytes,
): RaiiColError!void {
    const case_start = cg.current_case_content.content.len;
    const case_nl = cg.current_case_content.newline_count;
    const sids = cg.pool.getIdSlice(body_range);
    let idx: usize = 0;
    while (idx < sids.len) : (idx += 1) {
        if (idx + 1 == sids.len) {
            switch (cg.pool.getStmt(sids[idx])) {
                .Expr => |e| {
                    const is_assign = e != NO_NODE && switch (cg.pool.getExpr(e)) {
                        .Bin => |b| b.op == BinaryOp.Assign,
                        else => false,
                    };
                    if (is_assign) {
                        emitStmt(cg, sids[idx])?;
                        let brk = OwnedBytes.init(cg.alloc);
                        if (has_target_ty) {
                            const def_val: []const u8 = if (std.mem.eql(u8, target_payload_ty, "bool")) "false"
                                else if (std.mem.eql(u8, target_payload_ty, "void")) "{}"
                                else if (target_payload_ty.len > 0 && target_payload_ty[0] == '?') "null"
                                else "undefined";
                            if (std.mem.eql(u8, def_val, "null") || std.mem.eql(u8, def_val, "undefined") || !in_scope) {
                                brk.appendFmt("break :{s} {s};", .{ blk_label, def_val })?;
                            } else {
                                brk.appendFmt("break :{s} @as({s}, {s});", .{ blk_label, target_payload_ty, def_val })?;
                            }
                        } else {
                            brk.appendFmt("break :{s} {{}};", .{blk_label})?;
                        }
                        cg.writeToCase(brk.asSlice())?;
                    } else {
                        let tail = OwnedBytes.init(cg.alloc);
                        emitCatchTailExpr(cg, e, blk_label, payload_cp_ty, has_target_ty, target_payload_ty, in_scope, &tail)?;
                        cg.writeToCase(tail.asSlice())?;
                    }
                },
                else => emitStmt(cg, sids[idx])?,
            }
        } else {
            emitStmt(cg, sids[idx])?;
        }
    }
    out.appendSlice(std.mem.trim(u8, cg.current_case_content.asSlice()[case_start..], " \t\r\n"))?;
    cg.current_case_content.content.truncate(case_start);
    cg.current_case_content.newline_count = case_nl;
}
