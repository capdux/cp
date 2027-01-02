// cpc_cp/src/codegen/expr/call.cp
// 1:1 lossless port of `cpc/src/codegen/expr/call.rs` (split with `call_spawn.cp`
// so each file stays well under 1,450 LOC).
// Handles function calls, method calls, generic calls, cross-file & local tagged
// enum/union payload constructors, `super.method()`, receiver & omitted-receiver
// methods, primitive casts, `spawn`/`spawn.cpu`, closures, and default parameters.

import std from "std";
import { OwnedBytes, ManagedVec, RaiiColError } from "cap:col";
import { NO_NODE } from "../../span.cp";
import {
    IdRange, Ident, TypeId, TypeNode, ExprId, Expr, Lit,
    CallExpr, MemberExpr, CastExpr,
} from "../../ast.cp";
import {
    appendEscapedZigIdent, isZigArbitraryIntTypeName,
} from "../zig_escape.cp";
import { ReceiverMode } from "../prelude.cp";
import { Codegen } from "../state.cp";
import {
    splitBeforeGenericOrCall, resolveTypeAliasSym, mapTypeToOwned,
    fixedOrVecElemType, isBuiltinRaiiType, lookupMethod, resolveVarTypeName,
} from "../types_map.cp";
import { inferCpType } from "../types_infer.cp";
import { inferZigExprType } from "../types_infer_zig.cp";
import { checkBorrowOnExpr } from "../borrow.cp";
import { tryEmitIterChain } from "./iter_chain.cp";
import {
    emitSpawnCall, emitSpecialFreeCall, emitMemberSpecialCall,
    emitExprForParam, isVoidValueZigMapReceiver,
} from "./call_spawn.cp";
import { isZigTypeCtorProp } from "./error_flow.cp";
import {
    emitExprToOwned, lowerTemplateStream, maybeBoxJsval, maybeWrapTryCall,
    isContainerSinkMethod, wrapRaiiMoveExpr, wrapReceiverIfNeeded,
} from "./mod.cp";

fn isAsciiUpper(b: u8): bool {
    return b >= 'A' && b <= 'Z';
}

fn unwrapWrapperTypes(cg: *Codegen, start: TypeId): TypeId {
    let cur = start;
    let guard: usize = 0;
    while (cur != NO_NODE && guard < 12) : (guard += 1) {
        switch (cg.pool.getType(cur)) {
            .Optional => |inner| { cur = inner; },
            .BorrowType => |bt| { cur = bt.inner; },
            .Shared => |inner| { cur = inner; },
            .RawPtr => |rp| { cur = rp.inner; },
            else => break,
        }
    }
    return cur;
}

fn strInList(s: []const u8, list: []const ([]const u8)): bool {
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        if (std.mem.eql(u8, s, list[i])) return true;
    }
    return false;
}

fn isIterTerminalProp(prop: []const u8): bool {
    const xs: [10]([]const u8) = [
        "fold", "any", "all", "find", "position", "count", "sum", "min", "max", "forEach",
    ];
    return strInList(prop, &xs);
}

fn isBuiltinContainerTypeName(sym: []const u8): bool {
    const xs: [8]([]const u8) = [
        "BinaryHeap", "VecDeque", "BTreeMap", "BTreeSet", "Map", "Set", "HashMap", "HashSet",
    ];
    return strInList(sym, &xs);
}

fn isContainerMutProp(prop: []const u8): bool {
    const xs: [13]([]const u8) = [
        "push", "push_back", "push_front", "pop", "pop_back", "pop_front",
        "clear", "set", "put_all", "add", "delete", "insert", "remove",
    ];
    return strInList(prop, &xs);
}

fn isContainerReadProp(prop: []const u8): bool {
    const xs: [14]([]const u8) = [
        "get", "has", "keys", "values", "entries", "peek", "peek_front",
        "peek_back", "len", "is_empty", "min_key", "max_key", "min", "max",
    ];
    return strInList(prop, &xs);
}

fn isZigStdFirstArgTypeFn(callee_name: []const u8): bool {
    const fns: [10]([]const u8) = [
        "std.mem.zeroes", "std.mem.zeroInit", "std.mem.bytesAsValue", "std.mem.bytesAsSlice",
        "std.meta.Child", "std.meta.FieldEnum", "std.meta.DeclEnum", "std.meta.Tag",
        "std.math.maxInt", "std.math.minInt",
    ];
    return strInList(callee_name, &fns);
}

fn isIntCastTypeId(cg: *Codegen, tid: TypeId): bool {
    if (tid == NO_NODE) return false;
    switch (cg.pool.getType(tid)) {
        .U8, .I8, .U16, .I16, .I32, .U32, .I64, .U64,
        .I128, .U128, .ISize, .USize => return true,
        else => return false,
    }
}

fn isStringLikeTypeId(cg: *Codegen, tid: TypeId): bool {
    if (tid == NO_NODE) return false;
    switch (cg.pool.getType(tid)) {
        .String => return true,
        .Array => |elem| return elem != NO_NODE && switch (cg.pool.getType(elem)) { .U8 => true, else => false },
        .SentinelSlice => |ss| return ss.inner != NO_NODE && switch (cg.pool.getType(ss.inner)) { .U8 => true, else => false },
        .Ref => |id| {
            const sym = cg.astIdentText(id);
            return std.mem.eql(u8, sym, "string")
                || std.mem.eql(u8, sym, "String")
                || std.mem.eql(u8, sym, "[]const u8")
                || std.mem.eql(u8, sym, "[]u8");
        },
        else => return false,
    }
}

fn primCastTypeNode(sym: []const u8): TypeNode? {
    if (std.mem.eql(u8, sym, "i8")) return TypeNode.I8;
    if (std.mem.eql(u8, sym, "u8")) return TypeNode.U8;
    if (std.mem.eql(u8, sym, "i16")) return TypeNode.I16;
    if (std.mem.eql(u8, sym, "u16")) return TypeNode.U16;
    if (std.mem.eql(u8, sym, "i32")) return TypeNode.I32;
    if (std.mem.eql(u8, sym, "u32")) return TypeNode.U32;
    if (std.mem.eql(u8, sym, "i64")) return TypeNode.I64;
    if (std.mem.eql(u8, sym, "u64")) return TypeNode.U64;
    if (std.mem.eql(u8, sym, "i128")) return TypeNode.I128;
    if (std.mem.eql(u8, sym, "u128")) return TypeNode.U128;
    if (std.mem.eql(u8, sym, "isize")) return TypeNode.ISize;
    if (std.mem.eql(u8, sym, "usize")) return TypeNode.USize;
    if (std.mem.eql(u8, sym, "f32")) return TypeNode.F32;
    if (std.mem.eql(u8, sym, "f64")) return TypeNode.F64;
    if (std.mem.eql(u8, sym, "bool")) return TypeNode.Bool;
    return null;
}

fn collectNonReceiverParams(
    cg: *Codegen,
    params_range: IdRange,
    recv_mode: ReceiverMode,
    out: *ManagedVec<u32>,
): RaiiColError!void {
    const pids = cg.pool.getIdSlice(params_range);
    let i: usize = 0;
    while (i < pids.len) : (i += 1) {
        if (i == 0 && recv_mode != ReceiverMode.Static) {
            const p = cg.pool.getParam(pids[i]);
            const nm = cg.astIdentText(p.ident);
            if (std.mem.eql(u8, nm, "this") || std.mem.eql(u8, nm, "_") || std.mem.eql(u8, nm, "self")) {
                continue;
            }
        }
        out.push(pids[i])?;
    }
}

fn appendDefaultMethodArgs(
    cg: *Codegen,
    obj_expr: ExprId,
    obj_code: []const u8,
    prop: []const u8,
    given_len: usize,
    args_out: *OwnedBytes,
): RaiiColError!void {
    let type_lookup = OwnedBytes.init(cg.alloc);
    const ty = inferCpType(cg, obj_expr)?;
    if (ty != NO_NODE) {
        let mapped = mapTypeToOwned(cg, ty)?;
        type_lookup.appendSlice(mapped.asSlice())?;
    } else {
        type_lookup.appendSlice(obj_code)?;
    }
    const lm_opt = lookupMethod(cg, type_lookup.asSlice(), prop)?;
    if (lm := lm_opt) {
        let non_recv = ManagedVec<u32>.init(cg.alloc);
        collectNonReceiverParams(cg, lm.params, lm.receiver_mode, &non_recv)?;
        let idx = given_len;
        while (idx < non_recv.len) : (idx += 1) {
            const p = cg.pool.getParam(non_recv.items[idx]);
            if (p.default_expr != NO_NODE) {
                if (!args_out.isEmpty()) args_out.appendSlice(", ")?;
                let def = emitExprToOwned(cg, p.default_expr)?;
                args_out.appendSlice(def.asSlice())?;
            }
        }
    }
}

fn enumHasMethod(cg: *Codegen, eid: u32, name: []const u8): RaiiColError!bool {
    const en = cg.pool.getEnum(eid);
    const mids = cg.pool.getIdSlice(en.methods);
    let i: usize = 0;
    while (i < mids.len) : (i += 1) {
        if (std.mem.eql(u8, cg.astIdentText(cg.pool.getFunc(mids[i]).ident), name)) return true;
    }
    let needle = OwnedBytes.init(cg.alloc);
    needle.appendFmt("fn {s}(", .{name})?;
    const ezids = cg.pool.getIdSlice(en.extra_zig);
    let zi: usize = 0;
    while (zi < ezids.len) : (zi += 1) {
        const z = cg.astStrText(cg.pool.getStr(ezids[zi]));
        if (std.mem.indexOf(u8, z, needle.asSlice()) != null) return true;
    }
    return false;
}

fn emitTaggedVariantPayload(
    cg: *Codegen,
    prefix_expr: ExprId,
    prefix_literal: []const u8,
    variant_name: []const u8,
    aids: []const u32,
    is_expected_tuple: bool,
    out: *OwnedBytes,
): RaiiColError!void {
    let prefix_buf = OwnedBytes.init(cg.alloc);
    if (prefix_expr != NO_NODE) {
        let pc = emitExprToOwned(cg, prefix_expr)?;
        prefix_buf.appendSlice(pc.asSlice())?;
    } else {
        prefix_buf.appendSlice(prefix_literal)?;
    }
    out.appendFmt("{s}{{ .{s} = ", .{ prefix_buf.asSlice(), variant_name })?;
    if (aids.len == 0) {
        out.appendSlice("{}")?;
    } else if (aids.len == 1) {
        let emitted_tuple = false;
        if (is_expected_tuple) {
            switch (cg.pool.getExpr(aids[0])) {
                .Array => |items| {
                    emitted_tuple = true;
                    const iids = cg.pool.getIdSlice(items);
                    out.appendSlice(".{ ")?;
                    let k: usize = 0;
                    while (k < iids.len) : (k += 1) {
                        if (k > 0) out.appendSlice(", ")?;
                        let a = emitExprToOwned(cg, iids[k])?;
                        out.appendSlice(a.asSlice())?;
                    }
                    out.appendSlice(" }")?;
                },
                else => {},
            }
        }
        if (!emitted_tuple) {
            let a = emitExprToOwned(cg, aids[0])?;
            out.appendSlice(a.asSlice())?;
        }
    } else {
        out.appendSlice(".{ ")?;
        let k: usize = 0;
        while (k < aids.len) : (k += 1) {
            if (k > 0) out.appendSlice(", ")?;
            let a = emitExprToOwned(cg, aids[k])?;
            out.appendSlice(a.asSlice())?;
        }
        out.appendSlice(" }")?;
    }
    out.appendSlice(" }")?;
}

fn tryEmitTaggedEnumOrUnionCtor(
    cg: *Codegen,
    enum_name: []const u8,
    variant_name: []const u8,
    prefix_expr: ExprId,
    prefix_literal: []const u8,
    aids: []const u32,
    allow_method_fallback: bool,
    out: *OwnedBytes,
): RaiiColError!bool {
    const resolved_sym = resolveTypeAliasSym(cg, enum_name);
    const eid_opt = cg.enum_defs.get(enum_name) orelse cg.enum_defs.get(resolved_sym);
    if (eid := eid_opt) {
        const en = cg.pool.getEnum(eid);
        const is_method = enumHasMethod(cg, eid, variant_name)?;
        const vids = cg.pool.getIdSlice(en.variants);
        let is_variant = false;
        let is_expected_tuple = false;
        let vi: usize = 0;
        while (vi < vids.len) : (vi += 1) {
            const v = cg.pool.getEnumVariant(vids[vi]);
            if (std.mem.eql(u8, cg.astIdentText(v.ident), variant_name)) {
                is_variant = true;
                if (v.tuple_type != NO_NODE) {
                    switch (cg.pool.getType(v.tuple_type)) {
                        .Tuple => { is_expected_tuple = true; },
                        else => {},
                    }
                }
                break;
            }
        }
        if (is_method || !is_variant) {
            if (!allow_method_fallback) return false;
            out.appendFmt("{s}.{s}(", .{ prefix_literal, variant_name })?;
            let i: usize = 0;
            while (i < aids.len) : (i += 1) {
                if (i > 0) out.appendSlice(", ")?;
                let a = emitExprToOwned(cg, aids[i])?;
                out.appendSlice(a.asSlice())?;
            }
            out.appendByte(')')?;
            return true;
        }
        emitTaggedVariantPayload(cg, prefix_expr, prefix_literal, variant_name, aids, is_expected_tuple, out)?;
        return true;
    }

    const cid_opt = cg.class_defs.get(enum_name) orelse cg.class_defs.get(resolved_sym);
    if (cid := cid_opt) {
        const cd = cg.pool.getClass(cid);
        if (cd.is_union) {
            const mids = cg.pool.getIdSlice(cd.methods);
            let is_method = false;
            let mi: usize = 0;
            while (mi < mids.len) : (mi += 1) {
                if (std.mem.eql(u8, cg.astIdentText(cg.pool.getFunc(mids[mi]).ident), variant_name)) {
                    is_method = true;
                    break;
                }
            }
            const fids = cg.pool.getIdSlice(cd.fields);
            let is_variant = false;
            let fi: usize = 0;
            while (fi < fids.len) : (fi += 1) {
                if (std.mem.eql(u8, cg.astIdentText(cg.pool.getField(fids[fi]).ident), variant_name)) {
                    is_variant = true;
                    break;
                }
            }
            if (is_variant && !is_method) {
                emitTaggedVariantPayload(cg, prefix_expr, prefix_literal, variant_name, aids, false, out)?;
                return true;
            }
        }
    }
    return false;
}

fn checkTraitArgImpl(
    cg: *Codegen,
    arg_id: ExprId,
    trait_name: []const u8,
): RaiiColError!void {
    if (!cg.trait_defs.contains(trait_name) || arg_id == NO_NODE) return;
    let inner = arg_id;
    switch (cg.pool.getExpr(arg_id)) {
        .Move => |m| { inner = m; },
        .Borrow => |b| { inner = b.expr; },
        else => {},
    }
    switch (cg.pool.getExpr(inner)) {
        .Ident => |aid| {
            const asym = cg.astIdentText(aid);
            if (arg_cls := resolveVarTypeName(cg, asym)) {
                let implements = false;
                if (cid := cg.class_defs.get(arg_cls)) {
                    const cls = cg.pool.getClass(cid);
                    const impls = cg.pool.getIdSlice(cls.implements);
                    let ii: usize = 0;
                    while (ii < impls.len) : (ii += 1) {
                        if (std.mem.eql(u8, cg.astIdentText(cg.pool.getIdent(impls[ii])), trait_name)) {
                            implements = true;
                            break;
                        }
                    }
                    if (!implements) {
                        if (tid := cg.trait_defs.get(trait_name)) {
                            const tr = cg.pool.getTrait(tid);
                            const tmids = cg.pool.getIdSlice(tr.methods);
                            const cmids = cg.pool.getIdSlice(cls.methods);
                            let all_ok = true;
                            let ti: usize = 0;
                            while (ti < tmids.len) : (ti += 1) {
                                const tm = cg.pool.getMethodSig(tmids[ti]);
                                if (tm.default_body != null) continue;
                                const tname = cg.astIdentText(tm.ident);
                                let has_m = false;
                                let ci: usize = 0;
                                while (ci < cmids.len) : (ci += 1) {
                                    if (std.mem.eql(u8, cg.astIdentText(cg.pool.getFunc(cmids[ci]).ident), tname)) {
                                        has_m = true;
                                        break;
                                    }
                                }
                                if (!has_m) {
                                    all_ok = false;
                                    break;
                                }
                            }
                            implements = all_ok;
                        }
                    }
                }
                if (!implements) {
                    let msg = OwnedBytes.init(cg.alloc);
                    msg.appendFmt("Type '{s}' does not implement trait '{s}'", .{ arg_cls, trait_name })?;
                    cg.reportErrorAt(aid.span, msg.asSlice())?;
                }
            }
        },
        else => {},
    }
}

fn isEmittedLambdaIdent(s: []const u8): bool {
    if (s.len <= 7 || !std.mem.startsWith(u8, s, "lambda_")) return false;
    let i: usize = 7;
    while (i < s.len) : (i += 1) {
        if (s[i] < '0' || s[i] > '9') return false;
    }
    return true;
}

fn emitCallArgList(
    cg: *Codegen,
    aids: []const u32,
    params: []const u32,
    sink_leaf: []const u8,
    callee_name: []const u8,
    is_void_map_put: bool,
    out: *OwnedBytes,
): RaiiColError!void {
    let idx: usize = 0;
    while (idx < aids.len) : (idx += 1) {
        if (idx > 0) out.appendSlice(", ")?;
        const arg = aids[idx];
        let arg_is_move_param = false;
        const old_box = cg.expected_box_trait;
        const old_arr = cg.expected_array_elem_type;
        const old_fixed = cg.expected_fixed_array;
        cg.expected_fixed_array = false;

        let param_ty: TypeId = NO_NODE;
        if (idx < params.len) {
            const p = cg.pool.getParam(params[idx]);
            param_ty = p.ty;
            const el = fixedOrVecElemType(cg, param_ty)?;
            if (el != NO_NODE) {
                cg.expected_array_elem_type = el;
                cg.expected_fixed_array = switch (cg.pool.getType(param_ty)) { .FixedArray => true, else => false };
            }
            if (param_ty != NO_NODE) {
                switch (cg.pool.getType(param_ty)) {
                    .BoxDyn => |tr_id| { cg.expected_box_trait = cg.internStr(cg.astIdentText(tr_id))?; },
                    .Ref => |t_id| { checkTraitArgImpl(cg, arg, cg.astIdentText(t_id))?; },
                    else => {},
                }
            }
            if (arg != NO_NODE) {
                switch (cg.pool.getExpr(arg)) {
                    .Ident => |arg_id| {
                        const asym = cg.astIdentText(arg_id);
                        if (p.is_mut && cg.current_fn_params.contains(asym) && !cg.mutable_fn_params.contains(asym)) {
                            let msg = OwnedBytes.init(cg.alloc);
                            msg.appendFmt(
                                "Cannot pass read-only parameter '{s}' to mutable parameter '{s}'",
                                .{ asym, cg.astIdentText(p.ident) },
                            )?;
                            cg.reportErrorAt(arg_id.span, msg.asSlice())?;
                        } else if (p.is_move) {
                            if (cg.current_fn_params.contains(asym) && !cg.move_fn_params.contains(asym)) {
                                let msg = OwnedBytes.init(cg.alloc);
                                msg.appendFmt(
                                    "Cannot move borrowed reference or read-only parameter '{s}' into consuming parameter '{s}'",
                                    .{ asym, cg.astIdentText(p.ident) },
                                )?;
                                cg.reportErrorAt(arg_id.span, msg.asSlice())?;
                            }
                            arg_is_move_param = true;
                        }
                    },
                    else => {},
                }
            }
        }

        const saved_arg_type_ctx = cg.in_type_expr_ctx;
        const is_explicit_type_param = param_ty != NO_NODE && switch (cg.pool.getType(param_ty)) {
            .Ref => |rid| std.mem.eql(u8, cg.astIdentText(rid), "type"),
            else => false,
        };
        if (is_explicit_type_param || (idx == 0 && isZigStdFirstArgTypeFn(callee_name))) {
            cg.in_type_expr_ctx = true;
        }
        let gen_arg = OwnedBytes.init(cg.alloc);
        emitExprForParam(cg, arg, param_ty, &gen_arg)?;
        cg.in_type_expr_ctx = saved_arg_type_ctx;

        const is_empty_obj = arg != NO_NODE && switch (cg.pool.getExpr(arg)) { .Object => |fs| fs.len == 0, else => false };
        if (std.mem.eql(u8, gen_arg.asSlice(), ".{}")
            && (std.mem.eql(u8, callee_name, "std.mem.sort")
                || std.mem.eql(u8, callee_name, "std.mem.sortUnstable")
                || std.mem.startsWith(u8, callee_name, "std.sort.")
                || (is_void_map_put && idx + 1 == aids.len && is_empty_obj)))
        {
            gen_arg.clear();
            gen_arg.appendSlice("{}")?;
        }

        if (param_ty != NO_NODE) {
            let boxed = OwnedBytes.init(cg.alloc);
            maybeBoxJsval(cg, arg, gen_arg.asSlice(), param_ty, &boxed)?;
            gen_arg.clear();
            gen_arg.appendSlice(boxed.asSlice())?;
            switch (cg.pool.getType(param_ty)) {
                .Ref => |rid| {
                    if (std.mem.eql(u8, cg.astIdentText(rid), "BigInt")) {
                        const gs = gen_arg.asSlice();
                        if (gs.len == 0 || gs[0] != '&') {
                            let tmp = OwnedBytes.init(cg.alloc);
                            tmp.appendFmt("&{s}", .{gs})?;
                            gen_arg.clear();
                            gen_arg.appendSlice(tmp.asSlice())?;
                        }
                    }
                },
                else => {},
            }
        }
        const is_arrow_arg = arg != NO_NODE && switch (cg.pool.getExpr(arg)) { .Arrow => true, else => false };
        if (is_arrow_arg && isEmittedLambdaIdent(gen_arg.asSlice())) {
            let tmp = OwnedBytes.init(cg.alloc);
            tmp.appendFmt("@ptrCast(@constCast(&{s}))", .{gen_arg.asSlice()})?;
            gen_arg.clear();
            gen_arg.appendSlice(tmp.asSlice())?;
        }

        cg.expected_array_elem_type = old_arr;
        cg.expected_fixed_array = old_fixed;
        cg.expected_box_trait = old_box;

        if (arg_is_move_param || isContainerSinkMethod(sink_leaf)) {
            wrapRaiiMoveExpr(cg, arg, gen_arg.asSlice(), out)?;
        } else {
            out.appendSlice(gen_arg.asSlice())?;
        }
    }
}

pub fn emitExprCall(
    cg: *Codegen,
    expr_id: ExprId,
    out: *OwnedBytes,
): RaiiColError!void {
    if (expr_id == NO_NODE) {
        out.appendByte('0')?;
        return;
    }
    const call = switch (cg.pool.getExpr(expr_id)) {
        .Call => |c| c,
        else => {
            out.appendByte('0')?;
            return;
        },
    };
    checkBorrowOnExpr(cg, expr_id)?;
    const aids = cg.pool.getIdSlice(call.args);

    // 1. Member call fast paths (iterators, stream templates, builtins, containers, strings, enums, methods)
    if (call.callee != NO_NODE) {
        switch (cg.pool.getExpr(call.callee)) {
            .Member => |mid| {
                const mem = cg.pool.getMemberExpr(mid);
                const prop_buf = OwnedBytes.fromSlice(cg.alloc, cg.astIdentText(mem.prop))?;
                const prop = prop_buf.asSlice();

                if (isIterTerminalProp(prop)) {
                    if (tryEmitIterChain(cg, call, out)?) return;
                }

                if ((std.mem.eql(u8, prop, "write")
                    || std.mem.eql(u8, prop, "print")
                    || std.mem.eql(u8, prop, "writeAll")) && aids.len == 1)
                {
                    switch (cg.pool.getExpr(aids[0])) {
                        .Template => |tid| {
                            let pat = OwnedBytes.init(cg.alloc);
                            let args_s = OwnedBytes.init(cg.alloc);
                            lowerTemplateStream(cg, tid, &pat, &args_s)?;
                            let obj = emitExprToOwned(cg, mem.obj)?;
                            if (args_s.isEmpty()) {
                                out.appendFmt("{s}.print(\"{s}\", .{{}})", .{ obj.asSlice(), pat.asSlice() })?;
                            } else {
                                out.appendFmt("{s}.print(\"{s}\", .{{ {s}}})", .{ obj.asSlice(), pat.asSlice(), args_s.asSlice() })?;
                            }
                            return;
                        },
                        else => {},
                    }
                }

                const raw_obj_ty = unwrapWrapperTypes(cg, inferCpType(cg, mem.obj)?);
                if (emitMemberSpecialCall(cg, mem, prop, aids, raw_obj_ty, out)?) return;

                if (emitMemberContainerOrStringCall(cg, mem, prop, aids, raw_obj_ty, out)?) return;

                // Cross-file / module-qualified tagged enum & union payload constructors (`mod.Enum.Variant(v)`)
                if (mem.obj != NO_NODE) {
                    switch (cg.pool.getExpr(mem.obj)) {
                        .Member => |omid| {
                            const outer_mem = cg.pool.getMemberExpr(omid);
                            const ename = cg.astIdentText(outer_mem.prop);
                            if (tryEmitTaggedEnumOrUnionCtor(cg, ename, prop, mem.obj, "", aids, false, out)?) {
                                return;
                            }
                        },
                        .Ident => |id| {
                            const sym = cg.astIdentText(id);
                            if (tryEmitTaggedEnumOrUnionCtor(cg, sym, prop, NO_NODE, sym, aids, true, out)?) {
                                return;
                            }
                            if (std.mem.eql(u8, sym, "super")) {
                                emitSuperMethodCall(cg, mem, prop, aids, out)?;
                                return;
                            }
                            if (emitKnownReceiverMethodCall(cg, id, mem, prop, aids, out)?) return;
                        },
                        else => {},
                    }
                }
            },
            else => {},
        }
    }

    // 2. Ident callee fast paths (trampolines, enum cast, string/primitive cast, omitted-receiver class methods, print/println)
    if (call.callee != NO_NODE) {
        switch (cg.pool.getExpr(call.callee)) {
            .Ident => |ident| {
                const sym_buf = OwnedBytes.fromSlice(cg.alloc, cg.astIdentText(ident))?;
                const sym = sym_buf.asSlice();
                if (cg.local_trampolines.contains(sym)) {
                    out.appendFmt("__cp_trampoline_{s}.{s}(", .{ sym, sym })?;
                    let i: usize = 0;
                    while (i < aids.len) : (i += 1) {
                        if (i > 0) out.appendSlice(", ")?;
                        let a = emitExprToOwned(cg, aids[i])?;
                        out.appendSlice(a.asSlice())?;
                    }
                    out.appendByte(')')?;
                    return;
                }
                if (cg.enum_defs.contains(sym) && aids.len == 1) {
                    let ac = emitExprToOwned(cg, aids[0])?;
                    out.appendFmt(
                        "(if (comptime @typeInfo(@TypeOf({s})) == .int or @typeInfo(@TypeOf({s})) == .comptime_int) @as({s}, @enumFromInt({s})) else @as({s}, {s}))",
                        .{ ac.asSlice(), ac.asSlice(), sym, ac.asSlice(), sym, ac.asSlice() },
                    )?;
                    return;
                }
                if ((std.mem.eql(u8, sym, "string") || std.mem.eql(u8, sym, "String")) && aids.len == 1) {
                    let ac = emitExprToOwned(cg, aids[0])?;
                    const aty = inferCpType(cg, aids[0])?;
                    if (aty != NO_NODE) {
                        switch (cg.pool.getType(aty)) {
                            .Ref => |rid| {
                                if (eid := cg.enum_defs.get(cg.astIdentText(rid))) {
                                    if (enumHasMethod(cg, eid, "toString")?) {
                                        out.appendFmt("{s}.toString()", .{ac.asSlice()})?;
                                        return;
                                    }
                                    let az = inferZigExprType(cg, aids[0])?;
                                    if (az.asSlice().len > 0 && az.asSlice()[0] == '*' && !std.mem.startsWith(u8, az.asSlice(), "[*")) {
                                        out.appendFmt("@tagName({s}.*)", .{ac.asSlice()})?;
                                    } else {
                                        out.appendFmt("@tagName({s})", .{ac.asSlice()})?;
                                    }
                                    return;
                                }
                            },
                            else => {},
                        }
                    }
                    out.appendFmt("cp_string_from({s})", .{ac.asSlice()})?;
                    return;
                }
                if (aids.len == 1) {
                    if (pnode := primCastTypeNode(sym)) {
                        const tid = cg.pool.pushType(pnode)?;
                        const cast_eid = cg.pool.pushExpr(Expr{
                            Cast: CastExpr{ span: call.span, expr: aids[0], target_ty: tid },
                        })?;
                        let res = emitExprToOwned(cg, cast_eid)?;
                        out.appendSlice(res.asSlice())?;
                        return;
                    }
                    if ((isZigArbitraryIntTypeName(sym)
                        || std.mem.eql(u8, sym, "f16")
                        || std.mem.eql(u8, sym, "f80")
                        || std.mem.eql(u8, sym, "f128"))
                        && !cg.locals.contains(sym)
                        && !cg.fn_sigs.contains(sym)
                        && !cg.globals.contains(sym)
                        && !cg.modular_imported_symbols.contains(sym))
                    {
                        const tid = cg.pool.pushType(TypeNode{ Ref: ident })?;
                        const cast_eid = cg.pool.pushExpr(Expr{
                            Cast: CastExpr{ span: call.span, expr: aids[0], target_ty: tid },
                        })?;
                        let res = emitExprToOwned(cg, cast_eid)?;
                        out.appendSlice(res.asSlice())?;
                        return;
                    }
                }
                if (!cg.current_class_name.isEmpty()
                    && cg.current_receiver_mode != ReceiverMode.Static
                    && !cg.locals.contains(sym)
                    && !cg.fn_sigs.contains(sym))
                {
                    if (emitOmittedReceiverMethodCall(cg, ident, sym, aids, out)?) return;
                }
                if ((std.mem.eql(u8, sym, "print") || std.mem.eql(u8, sym, "println")) && aids.len == 1) {
                    switch (cg.pool.getExpr(aids[0])) {
                        .Template => |tid| {
                            let pat = OwnedBytes.init(cg.alloc);
                            let args_s = OwnedBytes.init(cg.alloc);
                            lowerTemplateStream(cg, tid, &pat, &args_s)?;
                            if (args_s.isEmpty()) {
                                out.appendFmt("std.debug.print(\"{s}\\n\", .{{}})", .{pat.asSlice()})?;
                            } else {
                                out.appendFmt("std.debug.print(\"{s}\\n\", .{{ {s}}})", .{ pat.asSlice(), args_s.asSlice() })?;
                            }
                            return;
                        },
                        else => {},
                    }
                }
                if ((std.mem.eql(u8, sym, "eprint") || std.mem.eql(u8, sym, "eprintln")) && aids.len == 1) {
                    switch (cg.pool.getExpr(aids[0])) {
                        .Template => |tid| {
                            let pat = OwnedBytes.init(cg.alloc);
                            let args_s = OwnedBytes.init(cg.alloc);
                            lowerTemplateStream(cg, tid, &pat, &args_s)?;
                            const nl: []const u8 = if (std.mem.eql(u8, sym, "eprintln")) "\\n" else "";
                            if (args_s.isEmpty()) {
                                out.appendFmt("std.debug.print(\"{s}{s}\", .{{}})", .{ pat.asSlice(), nl })?;
                            } else {
                                out.appendFmt("std.debug.print(\"{s}{s}\", .{{ {s}}})", .{ pat.asSlice(), nl, args_s.asSlice() })?;
                            }
                            return;
                        },
                        else => {},
                    }
                }
            },
            else => {},
        }
    }

    // 3. Resolve callee string (including `spawn.cpu`)
    let is_spawn_cpu = false;
    if (call.callee != NO_NODE) {
        switch (cg.pool.getExpr(call.callee)) {
            .Member => |mid| {
                const mem = cg.pool.getMemberExpr(mid);
                if (std.mem.eql(u8, cg.astIdentText(mem.prop), "cpu") && mem.obj != NO_NODE) {
                    switch (cg.pool.getExpr(mem.obj)) {
                        .Ident => |oid| {
                            is_spawn_cpu = std.mem.eql(u8, cg.astIdentText(oid), "spawn");
                        },
                        else => {},
                    }
                }
            },
            else => {},
        }
    }

    let callee_buf = OwnedBytes.init(cg.alloc);
    if (is_spawn_cpu) {
        callee_buf.appendSlice("@task_spawn_cpu")?;
    } else if (call.callee != NO_NODE) {
        switch (cg.pool.getExpr(call.callee)) {
            .Ident => |ident| {
                const sym = cg.astIdentText(ident);
                if (cg.is_state_machine && cg.locals.contains(sym) && !cg.inline_closure_params.contains(sym)) {
                    callee_buf.appendFmt("ctx.{s}", .{sym})?;
                } else {
                    callee_buf.appendSlice(sym)?;
                }
            },
            .Member => {
                const prev = cg.in_call_callee;
                cg.in_call_callee = true;
                let res = emitExprToOwned(cg, call.callee)?;
                cg.in_call_callee = prev;
                callee_buf.appendSlice(res.asSlice())?;
            },
            else => {
                let raw = emitExprToOwned(cg, call.callee)?;
                wrapReceiverIfNeeded(cg, call.callee, raw.asSlice(), &callee_buf)?;
            },
        }
    }
    const callee = callee_buf.asSlice();

    // 4. Spawn & special free calls
    if (emitSpawnCall(cg, callee, aids, out)?) return;
    if (emitSpecialFreeCall(cg, callee, aids, out)?) return;

    // 5. General free / member function call
    const fn_sig_id = cg.fn_sigs.get(callee) orelse NO_NODE;
    let params_vec = ManagedVec<u32>.init(cg.alloc);
    let has_method_params = false;
    if (fn_sig_id != NO_NODE) {
        const pids = cg.pool.getIdSlice(cg.pool.getFunc(fn_sig_id).params);
        let pi: usize = 0;
        while (pi < pids.len) : (pi += 1) {
            params_vec.push(pids[pi])?;
        }
    } else if (call.callee != NO_NODE) {
        switch (cg.pool.getExpr(call.callee)) {
            .Member => |mid| {
                const mem = cg.pool.getMemberExpr(mid);
                const obj_part: []const u8 = if (dot := std.mem.lastIndexOfScalar(u8, callee, '.'))
                    callee[0..dot]
                else
                    "";
                const lm_opt = if (obj_part.len > 0)
                    lookupMethod(cg, obj_part, cg.astIdentText(mem.prop))?
                else
                    null;
                if (lm := lm_opt) {
                    has_method_params = true;
                    collectNonReceiverParams(cg, lm.params, lm.receiver_mode, &params_vec)?;
                }
            },
            else => {},
        }
    }

    let is_zig_type_ctor = false;
    let is_void_map_put = false;
    if (call.callee != NO_NODE) {
        switch (cg.pool.getExpr(call.callee)) {
            .Member => |mid| {
                const mem = cg.pool.getMemberExpr(mid);
                const prop = cg.astIdentText(mem.prop);
                is_zig_type_ctor = isZigTypeCtorProp(prop)
                    || (!has_method_params && fn_sig_id == NO_NODE && prop.len > 0 && isAsciiUpper(prop[0]));
                if (std.mem.eql(u8, prop, "put")
                    || std.mem.eql(u8, prop, "putNoClobber")
                    || std.mem.eql(u8, prop, "putAssumeCapacity")
                    || std.mem.eql(u8, prop, "putAssumeCapacityNoClobber")
                    || std.mem.eql(u8, prop, "fetchPut")
                    || std.mem.eql(u8, prop, "fetchPutAssumeCapacity"))
                {
                    is_void_map_put = isVoidValueZigMapReceiver(cg, mem.obj)?;
                }
            },
            else => {},
        }
    }

    const saved_type_ctx = cg.in_type_expr_ctx;
    if (is_zig_type_ctor) cg.in_type_expr_ctx = true;

    const callee_leaf = if (dot := std.mem.lastIndexOfScalar(u8, callee, '.')) callee[dot + 1 ..] else callee;
    let args_buf = OwnedBytes.init(cg.alloc);
    emitCallArgList(cg, aids, params_vec.asSlice(), callee_leaf, callee, is_void_map_put, &args_buf)?;
    cg.in_type_expr_ctx = saved_type_ctx;

    // Default arguments
    if (aids.len < params_vec.len) {
        let di = aids.len;
        while (di < params_vec.len) : (di += 1) {
            const p = cg.pool.getParam(params_vec.items[di]);
            if (p.default_expr != NO_NODE) {
                if (!args_buf.isEmpty()) args_buf.appendSlice(", ")?;
                let def = emitExprToOwned(cg, p.default_expr)?;
                args_buf.appendSlice(def.asSlice())?;
            }
        }
    }

    let call_res = OwnedBytes.init(cg.alloc);
    if (call.is_comptime) {
        call_res.appendFmt("comptime {s}({s})", .{ callee, args_buf.asSlice() })?;
    } else if (!cg.is_state_machine && aids.len == 0) {
        let wrapped = false;
        if (call.callee != NO_NODE) {
            switch (cg.pool.getExpr(call.callee)) {
                .Member => |mid| {
                    const mem = cg.pool.getMemberExpr(mid);
                    const prop = cg.astIdentText(mem.prop);
                    if (mem.obj != NO_NODE) {
                        switch (cg.pool.getExpr(mem.obj)) {
                            .Ident => |id| {
                                const sym = cg.astIdentText(id);
                                const vty = cg.var_types.get(sym) orelse NO_NODE;
                                const is_dtor = std.mem.eql(u8, prop, "__cp_deinit")
                                    || std.mem.eql(u8, prop, "__cp_errdeinit")
                                    || (std.mem.eql(u8, prop, "release") && isBuiltinRaiiType(cg, vty));
                                if (is_dtor && cg.drop_flag_vars.contains(sym)) {
                                    call_res.appendFmt(
                                        "(blk: {{ if (!__{s}_moved) {{ __{s}_moved = true; {s}({s}); }} break :blk {{}}; }})",
                                        .{ sym, sym, callee, args_buf.asSlice() },
                                    )?;
                                    wrapped = true;
                                }
                            },
                            else => {},
                        }
                    }
                },
                else => {},
            }
        }
        if (!wrapped) {
            call_res.appendFmt("{s}({s})", .{ callee, args_buf.asSlice() })?;
        }
    } else {
        call_res.appendFmt("{s}({s})", .{ callee, args_buf.asSlice() })?;
    }

    const raw_ret_ty = if (fn_sig_id != NO_NODE) cg.pool.getFunc(fn_sig_id).return_type else NO_NODE;
    maybeWrapTryCall(cg, call_res.asSlice(), raw_ret_ty, out)?;
}

fn emitMemberContainerOrStringCall(
    cg: *Codegen,
    mem: MemberExpr,
    prop: []const u8,
    aids: []const u32,
    raw_obj_ty: TypeId,
    out: *OwnedBytes,
): RaiiColError!bool {
    let is_builtin_container = false;
    if (raw_obj_ty != NO_NODE) {
        switch (cg.pool.getType(raw_obj_ty)) {
            .Ref => |id| {
                const sym = cg.astIdentText(id);
                is_builtin_container = !cg.class_defs.contains(sym) && isBuiltinContainerTypeName(sym);
            },
            else => {},
        }
    }
    const is_array_type = raw_obj_ty != NO_NODE && switch (cg.pool.getType(raw_obj_ty)) {
        .Array => true,
        else => false,
    };

    if (std.mem.eql(u8, prop, "push") && is_array_type && aids.len >= 1) {
        let obj = emitExprToOwned(cg, mem.obj)?;
        let arg = emitExprToOwned(cg, aids[0])?;
        out.appendFmt("cp_array_push(&{s}, {s})", .{ obj.asSlice(), arg.asSlice() })?;
        return true;
    }
    if (std.mem.eql(u8, prop, "pop") && is_array_type) {
        let obj = emitExprToOwned(cg, mem.obj)?;
        out.appendFmt("cp_array_pop(&{s})", .{obj.asSlice()})?;
        return true;
    }
    if (std.mem.eql(u8, prop, "clear") && is_array_type) {
        let obj = emitExprToOwned(cg, mem.obj)?;
        out.appendFmt("cp_container_clear(&{s})", .{obj.asSlice()})?;
        return true;
    }
    if ((is_builtin_container && isContainerMutProp(prop)) || isContainerReadProp(prop)) {
        let obj = emitExprToOwned(cg, mem.obj)?;
        let args_buf = OwnedBytes.init(cg.alloc);
        let i: usize = 0;
        while (i < aids.len) : (i += 1) {
            if (i > 0) args_buf.appendSlice(", ")?;
            let a = emitExprToOwned(cg, aids[i])?;
            args_buf.appendSlice(a.asSlice())?;
        }
        appendDefaultMethodArgs(cg, mem.obj, obj.asSlice(), prop, aids.len, &args_buf)?;
        out.appendFmt("{s}.{s}({s})", .{ obj.asSlice(), prop, args_buf.asSlice() })?;
        return true;
    }
    if (std.mem.eql(u8, prop, "indexOf") && aids.len == 1) {
        let is_str_or_seq = mem.obj != NO_NODE && switch (cg.pool.getExpr(mem.obj)) {
            .Lit => |l| switch (l) { .Str => true, else => false },
            .Template => true,
            else => false,
        };
        if (!is_str_or_seq && raw_obj_ty != NO_NODE) {
            switch (cg.pool.getType(raw_obj_ty)) {
                .String, .Array, .SentinelSlice, .FixedArray => { is_str_or_seq = true; },
                .Ref => |id| {
                    const base = splitBeforeGenericOrCall(cg.astIdentText(id));
                    is_str_or_seq = std.mem.eql(u8, base, "string")
                        || std.mem.eql(u8, base, "String")
                        || std.mem.eql(u8, base, "[]const u8")
                        || std.mem.eql(u8, base, "[]u8")
                        || std.mem.eql(u8, base, "Array")
                        || std.mem.eql(u8, base, "ArrayList")
                        || std.mem.eql(u8, base, "Vec")
                        || std.mem.eql(u8, base, "List");
                },
                else => {},
            }
        }
        let is_user_struct = false;
        if (!is_str_or_seq) {
            if (mem.obj != NO_NODE) {
                switch (cg.pool.getExpr(mem.obj)) {
                    .Ident => |id| {
                        const sym = cg.astIdentText(id);
                        is_user_struct = cg.class_defs.contains(sym)
                            || cg.enum_defs.contains(sym)
                            || (!cg.var_types.contains(sym) && sym.len > 0 && isAsciiUpper(sym[0]));
                    },
                    else => {},
                }
            }
            if (!is_user_struct && raw_obj_ty != NO_NODE) {
                switch (cg.pool.getType(raw_obj_ty)) {
                    .Ref => |id| {
                        const base = splitBeforeGenericOrCall(cg.astIdentText(id));
                        is_user_struct = cg.class_defs.contains(base)
                            || cg.enum_defs.contains(base)
                            || (lookupMethod(cg, base, "indexOf")? != null)
                            || (base.len > 0 && isAsciiUpper(base[0]));
                    },
                    else => {},
                }
            }
        }
        if (!is_user_struct) {
            let obj = emitExprToOwned(cg, mem.obj)?;
            let arg = emitExprToOwned(cg, aids[0])?;
            out.appendFmt("cp_index_of({s}, {s})", .{ obj.asSlice(), arg.asSlice() })?;
            return true;
        }
    }
    if (std.mem.eql(u8, prop, "lastIndexOf") && aids.len == 1) {
        let obj = emitExprToOwned(cg, mem.obj)?;
        let arg = emitExprToOwned(cg, aids[0])?;
        out.appendFmt("cp_last_index_of({s}, {s})", .{ obj.asSlice(), arg.asSlice() })?;
        return true;
    }
    if (std.mem.eql(u8, prop, "includes") && aids.len == 1) {
        let obj = emitExprToOwned(cg, mem.obj)?;
        let arg = emitExprToOwned(cg, aids[0])?;
        out.appendFmt("cp_includes({s}, {s})", .{ obj.asSlice(), arg.asSlice() })?;
        return true;
    }
    if (std.mem.eql(u8, prop, "startsWith") && aids.len == 1) {
        let obj = emitExprToOwned(cg, mem.obj)?;
        let arg = emitExprToOwned(cg, aids[0])?;
        out.appendFmt("@import(\"std\").mem.startsWith(u8, {s}, {s})", .{ obj.asSlice(), arg.asSlice() })?;
        return true;
    }
    if (std.mem.eql(u8, prop, "endsWith") && aids.len == 1) {
        let obj = emitExprToOwned(cg, mem.obj)?;
        let arg = emitExprToOwned(cg, aids[0])?;
        out.appendFmt("@import(\"std\").mem.endsWith(u8, {s}, {s})", .{ obj.asSlice(), arg.asSlice() })?;
        return true;
    }
    if (std.mem.eql(u8, prop, "split") && aids.len == 1) {
        const is_arr = raw_obj_ty != NO_NODE && switch (cg.pool.getType(raw_obj_ty)) {
            .Array, .FixedArray => true,
            else => false,
        };
        const arg_int = switch (cg.pool.getExpr(aids[0])) {
            .Lit => |l| switch (l) { .Int => true, else => false },
            else => isIntCastTypeId(cg, inferCpType(cg, aids[0])?),
        };
        if (is_arr && arg_int) {
            const orig_ty = inferCpType(cg, mem.obj)?;
            let obj = emitExprToOwned(cg, mem.obj)?;
            let mid = emitExprToOwned(cg, aids[0])?;
            const is_fixed = orig_ty != NO_NODE && switch (cg.pool.getType(orig_ty)) { .FixedArray => true, else => false };
            if (is_fixed) {
                out.appendFmt("__cp_split_at_mut(&({s}), {s})", .{ obj.asSlice(), mid.asSlice() })?;
            } else {
                out.appendFmt("__cp_split_at_mut({s}, {s})", .{ obj.asSlice(), mid.asSlice() })?;
            }
            return true;
        }
    }
    if ((std.mem.eql(u8, prop, "slice") || std.mem.eql(u8, prop, "substring"))
        && aids.len >= 1 && aids.len <= 2)
    {
        let has_custom = false;
        let is_sliceable = false;
        if (raw_obj_ty != NO_NODE) {
            switch (cg.pool.getType(raw_obj_ty)) {
                .Array, .SentinelSlice => { is_sliceable = true; },
                .Ref => |id| {
                    const sym = cg.astIdentText(id);
                    if (cid := cg.class_defs.get(sym)) {
                        const mids = cg.pool.getIdSlice(cg.pool.getClass(cid).methods);
                        let mi: usize = 0;
                        while (mi < mids.len) : (mi += 1) {
                            if (std.mem.eql(u8, cg.astIdentText(cg.pool.getFunc(mids[mi]).ident), prop)) {
                                has_custom = true;
                                break;
                            }
                        }
                    }
                    is_sliceable = !has_custom
                        && (std.mem.eql(u8, sym, "string")
                            || std.mem.eql(u8, sym, "String")
                            || std.mem.eql(u8, sym, "Array")
                            || std.mem.eql(u8, sym, "Vec")
                            || std.mem.startsWith(u8, sym, "[]")
                            || std.mem.startsWith(u8, sym, "[*]"));
                },
                else => {},
            }
        }
        if (is_sliceable) {
            let obj = emitExprToOwned(cg, mem.obj)?;
            let start = emitExprToOwned(cg, aids[0])?;
            if (aids.len > 1) {
                let end = emitExprToOwned(cg, aids[1])?;
                out.appendFmt("cp_iter_slice({s})[@intCast({s})..@intCast({s})]", .{ obj.asSlice(), start.asSlice(), end.asSlice() })?;
            } else {
                out.appendFmt("cp_iter_slice({s})[@intCast({s})..]", .{ obj.asSlice(), start.asSlice() })?;
            }
            return true;
        }
    }
    if (std.mem.eql(u8, prop, "toLowerCase") && aids.len == 0) {
        let obj = emitExprToOwned(cg, mem.obj)?;
        out.appendFmt(
            "(blk: {{ var out = {s}.alloc(u8, {s}.len) catch unreachable; for ({s}, 0..) |c, i| out[i] = @import(\"std\").ascii.toLower(c); break :blk out; }})",
            .{ cg.currentAllocator(), obj.asSlice(), obj.asSlice() },
        )?;
        return true;
    }
    if (std.mem.eql(u8, prop, "toUpperCase") && aids.len == 0) {
        let obj = emitExprToOwned(cg, mem.obj)?;
        out.appendFmt(
            "(blk: {{ var out = {s}.alloc(u8, {s}.len) catch unreachable; for ({s}, 0..) |c, i| out[i] = @import(\"std\").ascii.toUpper(c); break :blk out; }})",
            .{ cg.currentAllocator(), obj.asSlice(), obj.asSlice() },
        )?;
        return true;
    }
    if (std.mem.eql(u8, prop, "replace") && aids.len == 2) {
        let obj = emitExprToOwned(cg, mem.obj)?;
        let arg = emitExprToOwned(cg, aids[0])?;
        let rep = emitExprToOwned(cg, aids[1])?;
        out.appendFmt(
            "@import(\"std\").mem.replaceOwned(u8, {s}, {s}, {s}, {s}) catch unreachable",
            .{ cg.currentAllocator(), obj.asSlice(), arg.asSlice(), rep.asSlice() },
        )?;
        return true;
    }
    if (std.mem.eql(u8, prop, "charCodeAt") && aids.len >= 1) {
        let obj = emitExprToOwned(cg, mem.obj)?;
        let arg = emitExprToOwned(cg, aids[0])?;
        out.appendFmt("@as(i32, @intCast({s}[@intCast({s})]))", .{ obj.asSlice(), arg.asSlice() })?;
        return true;
    }
    if (std.mem.eql(u8, prop, "match") && aids.len == 1) {
        let is_cls_enum = false;
        if (mem.obj != NO_NODE) {
            switch (cg.pool.getExpr(mem.obj)) {
                .Ident => |id| {
                    const sym = cg.astIdentText(id);
                    is_cls_enum = cg.class_defs.contains(sym) || cg.enum_defs.contains(sym) || (sym.len > 0 && isAsciiUpper(sym[0]));
                },
                else => {},
            }
        }
        const is_str_recv = (mem.obj != NO_NODE && switch (cg.pool.getExpr(mem.obj)) {
            .Lit => |l| switch (l) { .Str => true, else => false },
            .Template => true,
            else => false,
        }) || isStringLikeTypeId(cg, raw_obj_ty);
        let is_struct_recv = false;
        if (raw_obj_ty != NO_NODE) {
            switch (cg.pool.getType(raw_obj_ty)) {
                .Ref => |id| {
                    const sym = cg.astIdentText(id);
                    if (!std.mem.eql(u8, sym, "string") && !std.mem.eql(u8, sym, "String")
                        && !std.mem.eql(u8, sym, "[]const u8") && !std.mem.eql(u8, sym, "[]u8"))
                    {
                        is_struct_recv = cg.class_defs.contains(sym)
                            || cg.enum_defs.contains(sym)
                            || (lookupMethod(cg, sym, "match")? != null)
                            || (sym.len > 0 && isAsciiUpper(sym[0]));
                    }
                },
                else => {},
            }
        }
        const raw_arg_ty = unwrapWrapperTypes(cg, inferCpType(cg, aids[0])?);
        const is_regex_arg = switch (cg.pool.getExpr(aids[0])) {
            .New => |n| n.callee != NO_NODE && switch (cg.pool.getExpr(n.callee)) {
                .Ident => |id| std.mem.eql(u8, cg.astIdentText(id), "RegExp"),
                else => false,
            },
            else => false,
        } || (raw_arg_ty != NO_NODE && switch (cg.pool.getType(raw_arg_ty)) {
            .Ref => |id| std.mem.eql(u8, cg.astIdentText(id), "RegExp"),
            else => false,
        });
        const is_str_arg = switch (cg.pool.getExpr(aids[0])) {
            .Lit => |l| switch (l) { .Str => true, else => false },
            .Template => true,
            else => false,
        } || isStringLikeTypeId(cg, raw_arg_ty);
        if (!is_cls_enum && !is_struct_recv && !is_str_arg && (is_str_recv || is_regex_arg)) {
            let obj = emitExprToOwned(cg, mem.obj)?;
            let arg = emitExprToOwned(cg, aids[0])?;
            out.appendFmt("{s}.exec({s})", .{ arg.asSlice(), obj.asSlice() })?;
            return true;
        }
    }
    if ((std.mem.eql(u8, prop, "test") || std.mem.eql(u8, prop, "exec")) && aids.len == 1) {
        let is_type_recv = false;
        if (mem.obj != NO_NODE) {
            switch (cg.pool.getExpr(mem.obj)) {
                .Ident => |id| {
                    const sym = cg.astIdentText(id);
                    is_type_recv = cg.class_defs.contains(sym) || cg.enum_defs.contains(sym) || (sym.len > 0 && isAsciiUpper(sym[0]));
                },
                else => {},
            }
        }
        if (!is_type_recv) {
            let obj = emitExprToOwned(cg, mem.obj)?;
            let arg = emitExprToOwned(cg, aids[0])?;
            if (std.mem.eql(u8, prop, "test")) {
                out.appendFmt("{s}.@\"test\"({s})", .{ obj.asSlice(), arg.asSlice() })?;
            } else {
                out.appendFmt("{s}.exec({s})", .{ obj.asSlice(), arg.asSlice() })?;
            }
            return true;
        }
    }
    if (std.mem.eql(u8, prop, "toString") && aids.len == 0) {
        let obj = emitExprToOwned(cg, mem.obj)?;
        const oty = inferCpType(cg, mem.obj)?;
        if (oty != NO_NODE) {
            switch (cg.pool.getType(oty)) {
                .Ref => |id| {
                    if (eid := cg.enum_defs.get(cg.astIdentText(id))) {
                        if (enumHasMethod(cg, eid, "toString")?) {
                            out.appendFmt("{s}.toString()", .{obj.asSlice()})?;
                            return true;
                        }
                        let oz = inferZigExprType(cg, mem.obj)?;
                        if (oz.asSlice().len > 0 && oz.asSlice()[0] == '*' && !std.mem.startsWith(u8, oz.asSlice(), "[*")) {
                            out.appendFmt("@tagName({s}.*)", .{obj.asSlice()})?;
                        } else {
                            out.appendFmt("@tagName({s})", .{obj.asSlice()})?;
                        }
                        return true;
                    }
                },
                else => {},
            }
        }
        out.appendFmt("cp_string_from({s})", .{obj.asSlice()})?;
        return true;
    }
    return false;
}

fn emitSuperMethodCall(
    cg: *Codegen,
    mem: MemberExpr,
    prop: []const u8,
    aids: []const u32,
    out: *OwnedBytes,
): RaiiColError!void {
    if (cg.current_class_name.isEmpty()) {
        cg.reportErrorAt(mem.span, "'super' can only be used inside a class method")?;
        out.appendByte('0')?;
        return;
    }
    const c_name = cg.strSlice(cg.current_class_name);
    let super_name = OwnedBytes.init(cg.alloc);
    super_name.appendFmt("__super_{s}", .{prop})?;
    const lm_opt = lookupMethod(cg, c_name, super_name.asSlice())?;
    const lm = lm_opt orelse {
        let msg = OwnedBytes.init(cg.alloc);
        msg.appendFmt("Parent method 'super.{s}()' not found in class '{s}'", .{ prop, c_name })?;
        cg.reportErrorAt(mem.span, msg.asSlice())?;
        out.appendByte('0')?;
        return;
    };
    if (cg.moved_vars.contains("this") || cg.moved_vars.contains("_")) {
        cg.reportErrorAt(mem.span, "Use of moved value '_'")?;
    }
    if (lm.receiver_mode == ReceiverMode.Mut && cg.current_receiver_mode == ReceiverMode.ReadOnly) {
        let msg = OwnedBytes.init(cg.alloc);
        msg.appendFmt(
            "Cannot call mutable parent method 'super.{s}()' from a read-only method (add '*_' as first parameter)",
            .{prop},
        )?;
        cg.reportErrorAt(mem.span, msg.asSlice())?;
    } else if (lm.receiver_mode == ReceiverMode.Move && cg.current_receiver_mode != ReceiverMode.Move) {
        let msg = OwnedBytes.init(cg.alloc);
        msg.appendFmt(
            "Cannot call consuming parent method 'super.{s}()' from a non-move method (add 'move _' as first parameter)",
            .{prop},
        )?;
        cg.reportErrorAt(mem.span, msg.asSlice())?;
    }
    let args = OwnedBytes.init(cg.alloc);
    let i: usize = 0;
    while (i < aids.len) : (i += 1) {
        if (i > 0) args.appendSlice(", ")?;
        let a = emitExprToOwned(cg, aids[i])?;
        args.appendSlice(a.asSlice())?;
    }
    const self_str: []const u8 = if (cg.is_state_machine) "ctx.self" else "self";
    let call_res = OwnedBytes.init(cg.alloc);
    if (lm.receiver_mode == ReceiverMode.Move) {
        cg.markMoved("this")?;
        cg.markMoved("_")?;
        if (!cg.is_state_machine) {
            call_res.appendFmt(
                "(blk: {{ __self_moved = true; break :blk {s}.{s}({s}); }})",
                .{ self_str, super_name.asSlice(), args.asSlice() },
            )?;
        } else {
            call_res.appendFmt("{s}.{s}({s})", .{ self_str, super_name.asSlice(), args.asSlice() })?;
        }
    } else {
        call_res.appendFmt("{s}.{s}({s})", .{ self_str, super_name.asSlice(), args.asSlice() })?;
    }
    maybeWrapTryCall(cg, call_res.asSlice(), lm.ret_ty, out)?;
}

fn emitKnownReceiverMethodCall(
    cg: *Codegen,
    id: Ident,
    mem: MemberExpr,
    prop: []const u8,
    aids: []const u32,
    out: *OwnedBytes,
): RaiiColError!bool {
    const sym_buf = OwnedBytes.fromSlice(cg.alloc, cg.astIdentText(id))?;
    const sym = sym_buf.asSlice();
    const type_name = resolveVarTypeName(cg, sym) orelse return false;
    const lm_opt = lookupMethod(cg, type_name, prop)?;
    const lm = lm_opt orelse return false;
    const is_self_recv = std.mem.eql(u8, sym, "this") || std.mem.eql(u8, sym, "_");

    if (is_self_recv) {
        checkSelfReceiverCall(cg, id, sym, prop, lm.receiver_mode)?;
    } else {
        if (cg.moved_vars.contains(sym)) {
            let msg = OwnedBytes.init(cg.alloc);
            msg.appendFmt("Use of moved value '{s}'", .{sym})?;
            cg.reportErrorAt(id.span, msg.asSlice())?;
        }
        if (lm.receiver_mode == ReceiverMode.Mut && cg.current_fn_params.contains(sym) && !cg.mutable_fn_params.contains(sym)) {
            let msg = OwnedBytes.init(cg.alloc);
            msg.appendFmt("Cannot call mutable method '{s}()' on read-only parameter '{s}' (mark parameter as '{s}: *T')", .{ prop, sym, sym })?;
            cg.reportErrorAt(id.span, msg.asSlice())?;
        } else if (lm.receiver_mode == ReceiverMode.Move && cg.current_fn_params.contains(sym) && !cg.move_fn_params.contains(sym)) {
            let msg = OwnedBytes.init(cg.alloc);
            msg.appendFmt("Cannot call consuming 'move _' method '{s}()' on borrowed parameter '{s}' (mark parameter as 'move {s}')", .{ prop, sym, sym })?;
            cg.reportErrorAt(id.span, msg.asSlice())?;
        }
    }

    let non_recv = ManagedVec<u32>.init(cg.alloc);
    collectNonReceiverParams(cg, lm.params, lm.receiver_mode, &non_recv)?;
    let obj_code = emitExprToOwned(cg, mem.obj)?;
    let args_buf = OwnedBytes.init(cg.alloc);
    emitCallArgList(cg, aids, non_recv.asSlice(), prop, prop, false, &args_buf)?;

    let prop_esc = OwnedBytes.init(cg.alloc);
    appendEscapedZigIdent(&prop_esc, prop)?;
    const is_dtor = std.mem.eql(u8, prop, "__cp_deinit") || std.mem.eql(u8, prop, "__cp_errdeinit");

    let call_res = OwnedBytes.init(cg.alloc);
    if (lm.receiver_mode == ReceiverMode.Move) {
        if (is_self_recv) {
            cg.markMoved("this")?;
            cg.markMoved("_")?;
            if (!cg.is_state_machine) {
                call_res.appendFmt("(blk: {{ __self_moved = true; break :blk {s}.{s}({s}); }})", .{ obj_code.asSlice(), prop_esc.asSlice(), args_buf.asSlice() })?;
            } else {
                call_res.appendFmt("{s}.{s}({s})", .{ obj_code.asSlice(), prop_esc.asSlice(), args_buf.asSlice() })?;
            }
        } else {
            cg.markMoved(sym)?;
            if (!cg.is_state_machine && cg.drop_flag_vars.contains(sym)) {
                call_res.appendFmt("(blk: {{ __{s}_moved = true; break :blk {s}.{s}({s}); }})", .{ sym, obj_code.asSlice(), prop_esc.asSlice(), args_buf.asSlice() })?;
            } else {
                call_res.appendFmt("{s}.{s}({s})", .{ obj_code.asSlice(), prop_esc.asSlice(), args_buf.asSlice() })?;
            }
        }
    } else if (is_dtor && !is_self_recv && !cg.is_state_machine && cg.drop_flag_vars.contains(sym)) {
        call_res.appendFmt("(blk: {{ if (!__{s}_moved) {{ __{s}_moved = true; {s}.{s}({s}); }} break :blk {{}}; }})", .{ sym, sym, obj_code.asSlice(), prop_esc.asSlice(), args_buf.asSlice() })?;
    } else {
        call_res.appendFmt("{s}.{s}({s})", .{ obj_code.asSlice(), prop_esc.asSlice(), args_buf.asSlice() })?;
    }
    maybeWrapTryCall(cg, call_res.asSlice(), lm.ret_ty, out)?;
    return true;
}

fn checkSelfReceiverCall(
    cg: *Codegen,
    ident: Ident,
    recv_label: []const u8,
    method: []const u8,
    target_mode: ReceiverMode,
): RaiiColError!void {
    if (cg.moved_vars.contains("this") || cg.moved_vars.contains("_")) {
        let msg = OwnedBytes.init(cg.alloc);
        msg.appendFmt("Use of moved value '{s}'", .{ if (recv_label.len > 0) recv_label else "_" })?;
        cg.reportErrorAt(ident.span, msg.asSlice())?;
    }
    if (target_mode == ReceiverMode.Mut && cg.current_receiver_mode == ReceiverMode.ReadOnly) {
        let msg = OwnedBytes.init(cg.alloc);
        if (recv_label.len > 0) {
            msg.appendFmt("Cannot call mutable method '{s}.{s}()' inside a read-only method (add '*_' as first parameter)", .{ recv_label, method })?;
        } else {
            msg.appendFmt("Cannot call mutable method '{s}()' inside a read-only method (add '*_' as first parameter)", .{method})?;
        }
        cg.reportErrorAt(ident.span, msg.asSlice())?;
    } else if (target_mode == ReceiverMode.Move && cg.current_receiver_mode != ReceiverMode.Move) {
        let msg = OwnedBytes.init(cg.alloc);
        if (recv_label.len > 0) {
            msg.appendFmt("Cannot call consuming 'move _' method '{s}.{s}()' inside a non-move method (add 'move _' as first parameter)", .{ recv_label, method })?;
        } else {
            msg.appendFmt("Cannot call consuming 'move _' method '{s}()' inside a non-move method (add 'move _' as first parameter)", .{method})?;
        }
        cg.reportErrorAt(ident.span, msg.asSlice())?;
    }
}

fn emitOmittedReceiverMethodCall(
    cg: *Codegen,
    ident: Ident,
    sym: []const u8,
    aids: []const u32,
    out: *OwnedBytes,
): RaiiColError!bool {
    const c_name = cg.strSlice(cg.current_class_name);
    const lm_opt = lookupMethod(cg, c_name, sym)?;
    const lm = lm_opt orelse return false;
    checkSelfReceiverCall(cg, ident, "", sym, lm.receiver_mode)?;

    let non_recv = ManagedVec<u32>.init(cg.alloc);
    collectNonReceiverParams(cg, lm.params, lm.receiver_mode, &non_recv)?;
    let args_buf = OwnedBytes.init(cg.alloc);
    emitCallArgList(cg, aids, non_recv.asSlice(), sym, sym, false, &args_buf)?;

    let call_res = OwnedBytes.init(cg.alloc);
    if (lm.receiver_mode == ReceiverMode.Static) {
        const c_name_after = cg.strSlice(cg.current_class_name);
        let has_generics = false;
        if (cid := cg.class_defs.get(c_name_after)) {
            has_generics = cg.pool.getClass(cid).generic_params.len > 0;
        }
        const target_ns: []const u8 = if (has_generics) "@This()" else c_name_after;
        call_res.appendFmt("{s}.{s}({s})", .{ target_ns, sym, args_buf.asSlice() })?;
    } else {
        const self_str: []const u8 = if (cg.is_state_machine) "ctx.self" else "self";
        if (lm.receiver_mode == ReceiverMode.Move) {
            cg.markMoved("this")?;
            cg.markMoved("_")?;
            if (!cg.is_state_machine) {
                call_res.appendFmt(
                    "(blk: {{ __self_moved = true; break :blk {s}.{s}({s}); }})",
                    .{ self_str, sym, args_buf.asSlice() },
                )?;
            } else {
                call_res.appendFmt("{s}.{s}({s})", .{ self_str, sym, args_buf.asSlice() })?;
            }
        } else {
            call_res.appendFmt("{s}.{s}({s})", .{ self_str, sym, args_buf.asSlice() })?;
        }
    }
    maybeWrapTryCall(cg, call_res.asSlice(), lm.ret_ty, out)?;
    return true;
}
