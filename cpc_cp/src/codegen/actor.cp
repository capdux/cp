// cpc_cp/src/codegen/actor.cp
// Function emission (sync, decorated, `@arena`, `@pre`, `@c`/`extern`, C-ABI export,
// `~init()` / `~errinit()` idempotent drop guards, move receiver/param RAII drop flags)
// AND async CPS / BEAM state machine codegen (`emitAsyncStateMachine`).
// Source parity: `cpc/src/codegen/actor.rs`.

import std from "std";
import { OwnedBytes, ManagedVec, ManagedStringMap, RaiiColError } from "cap:col";
import { Span, NO_NODE } from "../span.cp";
import {
    IdRange, Ident, Function, BlockStmt, TypeId, TypeNode, ExprId, FuncId, MetaItem,
} from "../ast.cp";
import { ReceiverMode } from "./prelude.cp";
import { Codegen, CgStr } from "./state.cp";
import { escapeZigIdent } from "./zig_escape.cp";
import {
    buildDropCallSnippet, isNativeErrorUnionErr,
} from "./types_meta.cp";
import { mapTypeToOwned, mapTypeToZig } from "./types_map.cp";
import {
    fnNeedsFullBorrowAnalysis, collectFastUsedIdentsIfNeeded, computeLastUsesBlock,
} from "./borrow.cp";
import { emitExprToOwned } from "./expr/mod.cp";
import { emitStmt } from "./stmt.cp";
import {
    returnsBorrowedViewInCtx, isReceiverParamType, codeContainsWord,
    blockContainsIdent, isBuiltinRuntimeStubFn, isCAbiType,
    blockNeedsStateMachine, emitCurrentCase, extractLocalsSimple,
    emitContextLocalFields,
} from "./actor_cps.cp";

// ============================================================================
// Required Public Cross-Module Contract Entry Point
// ============================================================================

/// Emits a CPS async state machine (`<name>_Context`, `<name>_init`, and `<name>(ptr)`).
pub fn emitAsyncStateMachine(cg: *Codegen, fn_id: FuncId): RaiiColError!void {
    const cls_opt: ([]const u8)? = if (cg.current_class_name.isEmpty()) null else cg.strSlice(cg.current_class_name);
    return emitAsyncStateMachineForClass(cg, fn_id, cls_opt);
}

pub fn formatCallconvMeta(cg: *Codegen, m: MetaItem, out: *OwnedBytes): RaiiColError!void {
    out.clear();
    const margs = cg.pool.getIdSlice(m.args);
    let conv = OwnedBytes.init(cg.alloc);
    if (margs.len > 0) {
        switch (cg.pool.getMetaArg(margs[0])) {
            .Positional => |pe| {
                if (pe != NO_NODE) {
                    switch (cg.pool.getExpr(pe)) {
                        .Lit => |l| switch (l) {
                            .Str => |sr| {
                                const s = cg.astStrText(sr);
                                if (std.mem.startsWith(u8, s, ".") || std.mem.indexOfScalar(u8, s, '.') != null) {
                                    conv.appendSlice(s)?;
                                } else {
                                    conv.appendFmt(".{s}", .{s})?;
                                }
                            },
                            else => conv.appendSlice(".c")?,
                        },
                        .Ident => |id| {
                            const s = cg.astIdentText(id);
                            if (std.mem.startsWith(u8, s, ".") || std.mem.indexOfScalar(u8, s, '.') != null) {
                                conv.appendSlice(s)?;
                            } else {
                                conv.appendFmt(".{s}", .{s})?;
                            }
                        },
                        .EnumInit => |eiid| {
                            const ei = cg.pool.getEnumInit(eiid);
                            const en = cg.astIdentText(ei.enum_name);
                            const vn = cg.astIdentText(ei.variant_name);
                            if (en.len == 0) {
                                conv.appendFmt(".{s}", .{vn})?;
                            } else {
                                conv.appendFmt("{s}.{s}", .{ en, vn })?;
                            }
                        },
                        .Member => |mid| {
                            const mem = cg.pool.getMemberExpr(mid);
                            let obj = emitExprToOwned(cg, mem.obj)?;
                            conv.appendFmt("{s}.{s}", .{ obj.asSlice(), cg.astIdentText(mem.prop) })?;
                        },
                        else => {
                            let e = emitExprToOwned(cg, pe)?;
                            conv.appendSlice(e.asSlice())?;
                        },
                    }
                }
            },
            else => {},
        }
    }
    if (conv.isEmpty()) conv.appendSlice(".c")?;
    out.appendFmt("callconv({s}) ", .{conv.asSlice()})?;
}

// ============================================================================
// Function Logic Entry Point (`emitFunctionLogic` — sync + async + main)
// ============================================================================

fn copyStringSet(
    dst: *ManagedStringMap<u8>,
    src: *ManagedStringMap<u8>,
): RaiiColError!void {
    dst.clearRetainingCapacity();
    let si: usize = 0;
    const sc = src.slotCount();
    while (si < sc) : (si += 1) {
        if (src.isOccupied(si)) {
            dst.put(src.keyAt(si), src.valueAt(si))?;
        }
    }
}

pub fn emitFunctionLogic(
    cg: *Codegen,
    fn_id: FuncId,
    class_name: ([]const u8)?,
): RaiiColError!void {
    const prev_fast = cg.fast_borrow_path;
    const prev_comptime = cg.is_comptime;
    const prev_container_const = cg.in_container_const;
    const prev_type_expr_ctx = cg.in_type_expr_ctx;
    let saved_type_params = ManagedStringMap<u8>.init(cg.alloc);
    let saved_local_type_ns = ManagedStringMap<u8>.init(cg.alloc);
    if (cg.fn_nesting_depth > 0) {
        copyStringSet(*saved_type_params, *cg.type_param_names)?;
        copyStringSet(*saved_local_type_ns, *cg.local_type_namespace_vars)?;
    }
    cg.fn_nesting_depth += 1;
    cg.is_comptime = false;
    cg.in_container_const = false;
    cg.in_type_expr_ctx = false;
    defer {
        cg.fn_nesting_depth -= 1;
        if (cg.fn_nesting_depth > 0) {
            copyStringSet(*cg.type_param_names, *saved_type_params) catch {};
            copyStringSet(*cg.local_type_namespace_vars, *saved_local_type_ns) catch {};
        }
        cg.fast_borrow_path = prev_fast;
        cg.is_comptime = prev_comptime;
        cg.in_container_const = prev_container_const;
        cg.in_type_expr_ctx = prev_type_expr_ctx;
    }
    // Copy `class_name` into an owned buffer so `cg.internStr(...)` reallocations
    // inside `emitFunctionLogicInner` can never invalidate the slice.
    let owned_cls = OwnedBytes.init(cg.alloc);
    let stable_cls: ([]const u8)? = null;
    if (c := class_name) {
        owned_cls.appendSlice(c)?;
        stable_cls = owned_cls.asSlice();
    }
    emitFunctionLogicInner(cg, fn_id, stable_cls)?;
}

fn resolveZigFnName(cg: *Codegen, f: Function): RaiiColError!OwnedBytes {
    const raw = cg.astIdentText(f.ident);
    if (std.mem.eql(u8, raw, "main") && (!cg.is_lib_mode || f.is_async)) {
        return OwnedBytes.fromSlice(cg.alloc, "cp_main");
    }
    if (std.mem.eql(u8, raw, "test")) {
        return OwnedBytes.fromSlice(cg.alloc, "cp_test");
    }
    if (std.mem.eql(u8, raw, "and") || std.mem.eql(u8, raw, "or") || std.mem.eql(u8, raw, "orelse")) {
        let out = OwnedBytes.init(cg.alloc);
        out.appendFmt("@\"{s}\"", .{raw})?;
        return out;
    }
    return OwnedBytes.fromSlice(cg.alloc, raw);
}

fn emitFunctionLogicInner(
    cg: *Codegen,
    fn_id: FuncId,
    class_name: ([]const u8)?,
): RaiiColError!void {
    const func = cg.pool.getFunc(fn_id);
    if (class_name == null && isBuiltinRuntimeStubFn(cg, func)) return;

    const zig_name_buf = resolveZigFnName(cg, func)?;
    const zig_name = zig_name_buf.asSlice();
    const fn_raw_buf = OwnedBytes.fromSlice(cg.alloc, cg.astIdentText(func.ident))?;
    const fn_raw_name = fn_raw_buf.asSlice();

    if (c := class_name) {
        let full_z = OwnedBytes.init(cg.alloc);
        full_z.appendFmt("{s}_{s}", .{ c, zig_name })?;
        cg.current_zig_fn_name = cg.internStr(full_z.asSlice())?;
        cg.current_class_name = cg.internStr(c)?;
    } else {
        cg.current_zig_fn_name = cg.internStr(zig_name)?;
        cg.current_class_name = CgStr.empty();
    }
    cg.current_fn_zig_name = cg.internStr(zig_name)?;
    cg.current_func_name = cg.internStr(fn_raw_name)?;
    if (func.span.start != 0 || func.span.end != 0) {
        cg.current_fn_span = func.span;
    }
    cg.current_stmt_span = Span.empty();
    cg.drop_flag_vars.clearRetainingCapacity();
    cg.drop_flag_aliases.clearRetainingCapacity();

    cg.current_receiver_mode = if (class_name != null)
        cg.getFuncReceiverMode(func)
    else
        ReceiverMode.Static;
    cg.is_class_method = class_name != null && cg.current_receiver_mode != ReceiverMode.Static;
    cg.is_main = class_name == null
        && std.mem.eql(u8, fn_raw_name, "main")
        && !cg.is_lib_mode
        && (!cg.modular_mode || cg.modular_is_entry);
    cg.current_fn_is_async = func.is_async;

    // Initialize lifetime / NLL state for this function
    cg.current_scope_depth = 1;
    cg.var_scope_depth.clearRetainingCapacity();
    cg.var_is_ref_struct.clearRetainingCapacity();
    cg.loop_borrowed_containers.clearRetainingCapacity();
    cg.current_fn_params.clearRetainingCapacity();
    cg.mutable_fn_params.clearRetainingCapacity();
    cg.move_fn_params.clearRetainingCapacity();
    cg.var_types.clearRetainingCapacity();
    cg.const_vars.clearRetainingCapacity();
    cg.local_trampolines.clearRetainingCapacity();
    cg.current_fn_ret_ty = func.return_type;
    cg.current_stmt_idx = 0;
    cg.last_use_map.clearRetainingCapacity();

    const use_fast = !cg.force_slow_borrow_path
        && !func.is_async
        && cg.current_receiver_mode != ReceiverMode.Mut
        && cg.current_receiver_mode != ReceiverMode.Move
        && !fnNeedsFullBorrowAnalysis(cg, func.params, func.return_type, func.body.body);
    cg.fast_borrow_path = use_fast;
    cg.fast_used_idents.clearRetainingCapacity();
    if (use_fast) {
        cg.fast_borrow_path_hits += 1;
        collectFastUsedIdentsIfNeeded(cg, func.body)?;
    } else {
        cg.slow_borrow_path_hits += 1;
        let stmt_counter: usize = 0;
        computeLastUsesBlock(cg, func.body, &stmt_counter)?;
    }

    if (c := class_name) {
        if (cg.current_receiver_mode != ReceiverMode.Static) {
            cg.current_fn_params.put("this", 1)?;
            cg.current_fn_params.put("_", 1)?;
            cg.current_fn_params.put("self", 1)?;
            cg.var_scope_depth.put("this", 0)?;
            cg.var_scope_depth.put("_", 0)?;
            cg.var_scope_depth.put("self", 0)?;
            const cid = cg.pool.makeIdent(Span.empty(), c)?;
            const cls_ty = cg.pool.pushType(TypeNode{ Ref: cid })?;
            cg.var_types.put("this", cls_ty)?;
            cg.var_types.put("_", cls_ty)?;
            if (cg.current_receiver_mode == ReceiverMode.Mut || cg.current_receiver_mode == ReceiverMode.Move) {
                cg.mutable_fn_params.put("this", 1)?;
                cg.mutable_fn_params.put("_", 1)?;
            }
            if (cg.current_receiver_mode == ReceiverMode.Move) {
                cg.move_fn_params.put("this", 1)?;
                cg.move_fn_params.put("_", 1)?;
            }
        }
    }

    if (cg.fn_nesting_depth <= 1) {
        cg.type_param_names.clearRetainingCapacity();
        cg.local_type_namespace_vars.clearRetainingCapacity();
    }
    const gp_ids = cg.pool.getIdSlice(func.generic_params);
    let gi: usize = 0;
    while (gi < gp_ids.len) : (gi += 1) {
        switch (cg.pool.getGenericParam(gp_ids[gi])) {
            .Type => |gt| {
                const gname = cg.astIdentText(gt.ident);
                cg.type_param_names.put(gname, 1)?;
                cg.local_type_namespace_vars.put(gname, 1)?;
            },
            else => {},
        }
    }

    const pids = cg.pool.getIdSlice(func.params);
    let pi: usize = 0;
    while (pi < pids.len) : (pi += 1) {
        const p = cg.pool.getParam(pids[pi]);
        const pname = cg.astIdentText(p.ident);
        if (std.mem.eql(u8, pname, "this") || std.mem.eql(u8, pname, "_")) continue;
        cg.current_fn_params.put(pname, 1)?;
        cg.var_scope_depth.put(pname, 0)?;
        cg.var_types.put(pname, p.ty)?;
        let is_type_param = false;
        if (p.ty != NO_NODE) {
            switch (cg.pool.getType(p.ty)) {
                .Ref => |rid| {
                    const rsym = cg.astIdentText(rid);
                    if (std.mem.eql(u8, rsym, "type")) {
                        is_type_param = true;
                        cg.type_param_names.put(pname, 1)?;
                        cg.local_type_namespace_vars.put(pname, 1)?;
                    }
                    if (cg.ref_classes.contains(rsym)) {
                        cg.var_is_ref_struct.put(pname, 1)?;
                    }
                },
                else => {},
            }
        }
        if (!is_type_param) {
            * = cg.type_param_names.remove(pname);
            * = cg.local_type_namespace_vars.remove(pname);
        }
        if (p.is_mut || p.is_move) cg.mutable_fn_params.put(pname, 1)?;
        if (p.is_move) cg.move_fn_params.put(pname, 1)?;
    }

    // Branch 1: Synchronous non-main function
    if (!func.is_async && !cg.is_main) {
        emitSyncFunction(cg, fn_id, class_name, zig_name)?;
        return;
    }

    // Branch 2: Non-async `main` without suspension points (direct `cp_main(ptr)`)
    if (!cg.is_beam_mode && cg.is_main && !func.is_async && !blockNeedsStateMachine(cg, func.body)) {
        emitSyncMainWrapper(cg, fn_id, zig_name)?;
        return;
    }

    // Branch 3: Full CPS / BEAM Async State Machine
    emitAsyncStateMachineForClass(cg, fn_id, class_name)?;
}

// ============================================================================
// Synchronous Function Emission
// ============================================================================

fn emitSyncFunction(
    cg: *Codegen,
    fn_id: FuncId,
    class_name: ([]const u8)?,
    zig_name: []const u8,
): RaiiColError!void {
    const func = cg.pool.getFunc(fn_id);
    const fn_raw_buf = OwnedBytes.fromSlice(cg.alloc, cg.astIdentText(func.ident))?;
    const fn_raw_name = fn_raw_buf.asSlice();
    cg.is_state_machine = false;
    cg.locals.clearRetainingCapacity();
    cg.local_renames.clearRetainingCapacity();
    cg.moved_vars.clearRetainingCapacity();

    const zig_ret_buf = computeSyncRetType(cg, func)?;
    const zig_ret_ty = zig_ret_buf.asSlice();

    let params_str = OwnedBytes.init(cg.alloc);
    if (c := class_name) {
        if (cg.current_receiver_mode != ReceiverMode.Static) {
            const ptr_type = computeSelfParamType(cg, func, c)?;
            cg.setLocalZigType("self", ptr_type.asSlice())?;
            params_str.appendFmt("self: {s}", .{ptr_type.asSlice()})?;
        }
    }

    let is_c = false;
    let is_inline = false;
    let is_noinline = false;
    let has_c_export_meta = false;
    let has_export_meta = false;
    let has_callconv_meta = false;
    let explicit_noalias = false;
    let is_fn_arena = false;
    let c_alias_opt: ([]const u8)? = null;
    let callconv_buf = OwnedBytes.init(cg.alloc);

    const metas = cg.pool.getIdSlice(func.meta);
    let mi: usize = 0;
    while (mi < metas.len) : (mi += 1) {
        const m = cg.pool.getMetaItem(metas[mi]);
        const mn = cg.astIdentText(m.name);
        if (std.mem.eql(u8, mn, "c")) {
            is_c = true;
            const margs = cg.pool.getIdSlice(m.args);
            if (margs.len > 0) {
                switch (cg.pool.getMetaArg(margs[0])) {
                    .Positional => |pe| {
                        if (pe != NO_NODE) {
                            switch (cg.pool.getExpr(pe)) {
                                .Lit => |l| switch (l) {
                                    .Str => |sr| { c_alias_opt = cg.astStrText(sr); },
                                    else => {},
                                },
                                else => {},
                            }
                        }
                    },
                    else => {},
                }
            }
        } else if (std.mem.eql(u8, mn, "extern")) {
            is_c = true;
        } else if (std.mem.eql(u8, mn, "inline")) {
            is_inline = true;
        } else if (std.mem.eql(u8, mn, "noinline")) {
            is_noinline = true;
        } else if (std.mem.eql(u8, mn, "c_export")) {
            has_c_export_meta = true;
        } else if (std.mem.eql(u8, mn, "export")) {
            has_export_meta = true;
        } else if (std.mem.eql(u8, mn, "noalias")) {
            explicit_noalias = true;
        } else if (std.mem.eql(u8, mn, "arena")) {
            is_fn_arena = true;
        } else if (std.mem.eql(u8, mn, "callconv")) {
            has_callconv_meta = true;
            formatCallconvMeta(cg, m, &callconv_buf)?;
        }
    }
    if (!has_callconv_meta && is_c) {
        callconv_buf.appendSlice("callconv(.c) ")?;
    }

    const body_sids = cg.pool.getIdSlice(func.body.body);
    const is_extern_decl = is_c && body_sids.len == 0;
    const fn_allows_noalias = class_name == null && !is_c && !is_extern_decl
        && !has_callconv_meta && !func.is_unsafe && explicit_noalias;

    // Generic parameters
    const gp_ids = cg.pool.getIdSlice(func.generic_params);
    const pids = cg.pool.getIdSlice(func.params);
    let gi: usize = 0;
    while (gi < gp_ids.len) : (gi += 1) {
        switch (cg.pool.getGenericParam(gp_ids[gi])) {
            .Type => |gt| {
                const gname = cg.astIdentText(gt.ident);
                if (!paramListHasNameOrGeneric(cg, pids, gname)) {
                    if (params_str.len > 0) params_str.appendSlice(", ")?;
                    params_str.appendFmt("comptime {s}: type", .{gname})?;
                    cg.setLocalZigType(gname, "type")?;
                }
            },
            .Const => |gc| {
                const gname = cg.astIdentText(gc.ident);
                if (!paramListHasName(cg, pids, gname)) {
                    if (params_str.len > 0) params_str.appendSlice(", ")?;
                    const mty = mapTypeToOwned(cg, gc.ty)?;
                    const gname_now = cg.astIdentText(gc.ident);
                    params_str.appendFmt("comptime {s}: {s}", .{ gname_now, mty.asSlice() })?;
                    cg.setLocalZigType(gname_now, mty.asSlice())?;
                }
            },
        }
    }

    // Value parameters
    let mutable_copy_params = ManagedVec<CgStr>.init(cg.alloc);
    let receiver_skipped = false;
    let pi: usize = 0;
    while (pi < pids.len) : (pi += 1) {
        const p = cg.pool.getParam(pids[pi]);
        const pname_buf = OwnedBytes.fromSlice(cg.alloc, cg.astIdentText(p.ident))?;
        const pname = pname_buf.asSlice();
        if (cg.is_class_method && !receiver_skipped
            && (std.mem.eql(u8, pname, "this")
                || std.mem.eql(u8, pname, "self")
                || (pi == 0 && std.mem.eql(u8, pname, "_") && isReceiverParamType(cg, p.ty, class_name))))
        {
            receiver_skipped = true;
            continue;
        }
        if (std.mem.eql(u8, pname, "...")) {
            if (params_str.len > 0) params_str.appendSlice(", ")?;
            params_str.appendSlice("...")?;
            continue;
        }
        const mapped_ty = mapSyncParamType(cg, p.ty, p.is_mut, gp_ids)?;
        cg.setLocalZigType(pname, mapped_ty.asSlice())?;
        if (params_str.len > 0) params_str.appendSlice(", ")?;

        const is_mut_borrow_or_ptr = p.ty != NO_NODE && switch (cg.pool.getType(p.ty)) {
            .RawPtr => true,
            .BorrowType => |bt| bt.is_mut,
            else => false,
        };
        const needs_mut_copy = !is_extern_decl && p.is_mut && !p.is_comptime
            && !std.mem.eql(u8, pname, "this")
            && !std.mem.eql(u8, pname, "_")
            && !std.mem.eql(u8, pname, "self")
            && !is_mut_borrow_or_ptr;

        let emit_name = OwnedBytes.init(cg.alloc);
        if (needs_mut_copy) {
            mutable_copy_params.push(cg.internStr(pname)?)?;
            emit_name.appendFmt("_cp_{s}", .{pname})?;
        } else if (std.mem.eql(u8, pname, "_")
            && !func.is_static
            && !cg.locals.contains("self")
            && (blockContainsIdent(cg, func.body, "this")?
                || blockContainsIdent(cg, func.body, "self")?
                || blockContainsIdent(cg, func.body, "_")?))
        {
            cg.setLocalZigType("self", mapped_ty.asSlice())?;
            emit_name.appendSlice("self")?;
        } else if (std.mem.eql(u8, pname, "this")) {
            cg.setLocalZigType("self", mapped_ty.asSlice())?;
            emit_name.appendSlice("self")?;
        } else {
            const shadows = cg.globals.contains(pname)
                || cg.fn_sigs.contains(pname)
                || cg.class_defs.contains(pname)
                || cg.enum_defs.contains(pname)
                || cg.trait_defs.contains(pname)
                || cg.error_sets.contains(pname)
                || std.mem.eql(u8, pname, "std")
                || std.mem.eql(u8, pname, "test")
                || std.mem.eql(u8, pname, "expect_eq")
                || std.mem.eql(u8, pname, "main");
            if (shadows) {
                emit_name.appendFmt("_p_{s}", .{pname})?;
                cg.param_shadow_renames.put(pname, cg.internStr(emit_name.asSlice())?)?;
            } else {
                const zn = cg.bindLocalZigName(pname)?;
                emit_name.appendSlice(zn.asSlice())?;
            }
        }
        const comptime_p: []const u8 = if (p.is_comptime) "comptime " else "";
        const noalias_p: []const u8 = if (p.is_noalias || (fn_allows_noalias && !p.is_comptime)) "noalias " else "";
        params_str.appendFmt("{s}{s}{s}: {s}", .{ comptime_p, noalias_p, emit_name.asSlice(), mapped_ty.asSlice() })?;
    }

    extractLocalsSimple(cg, func.body)?;

    // Extern declaration only (`@c fn foo(...): T;`)
    if (is_extern_decl) {
        const c_pub: []const u8 = if (func.is_pub) "pub " else "";
        if (alias := c_alias_opt) {
            let ext_l = OwnedBytes.init(cg.alloc);
            ext_l.appendFmt("\nextern \"c\" fn {s}({s}) {s}{s};", .{ alias, params_str.asSlice(), callconv_buf.asSlice(), zig_ret_ty })?;
            if (class_name != null || !cg.emitted_extern_fns.contains(alias)) {
                if (class_name == null) cg.emitted_extern_fns.put(alias, 1)?;
                cg.writeln(ext_l.asSlice())?;
            }
            let al_l = OwnedBytes.init(cg.alloc);
            al_l.appendFmt("{s}const {s} = {s};", .{ c_pub, zig_name, alias })?;
            cg.writeln(al_l.asSlice())?;
        } else {
            if (class_name == null) {
                if (cg.emitted_extern_fns.contains(zig_name)) return;
                cg.emitted_extern_fns.put(zig_name, 1)?;
            }
            let ext_l = OwnedBytes.init(cg.alloc);
            ext_l.appendFmt("\n{s}extern \"c\" fn {s}({s}) {s}{s};", .{ c_pub, zig_name, params_str.asSlice(), callconv_buf.asSlice(), zig_ret_ty })?;
            cg.writeln(ext_l.asSlice())?;
        }
        return;
    }

    const inline_kw: []const u8 = if (is_inline) "inline " else if (is_noinline) "noinline " else "";
    const pub_prefix: []const u8 = if (class_name != null)
        if (func.is_pub
            || std.mem.eql(u8, fn_raw_name, "init")
            || std.mem.eql(u8, fn_raw_name, "release")
            || std.mem.eql(u8, fn_raw_name, "_create")
            || std.mem.startsWith(u8, fn_raw_name, "__"))
            "pub "
        else
            ""
    else
        "pub ";

    let is_c_export = has_c_export_meta;
    if (!is_c_export && has_export_meta) {
        if (is_c || has_callconv_meta) {
            is_c_export = true;
        } else if (class_name == null && gp_ids.len == 0 && !func.is_async && inline_kw.len == 0) {
            let all_c_abi = func.return_type == NO_NODE || isCAbiType(cg, func.return_type, 0);
            let k: usize = 0;
            while (k < pids.len && all_c_abi) : (k += 1) {
                if (!isCAbiType(cg, cg.pool.getParam(pids[k]).ty, 0)) all_c_abi = false;
            }
            is_c_export = all_c_abi;
        }
    }
    const export_kw: []const u8 = if (is_c_export) "export " else "";

    cg.recordSourceLocation(func.span)?;
    let fn_hdr = OwnedBytes.init(cg.alloc);
    fn_hdr.appendFmt(
        "\n{s}{s}{s}fn {s}({s}) {s}{s} {{",
        .{ pub_prefix, export_kw, inline_kw, zig_name, params_str.asSlice(), callconv_buf.asSlice(), zig_ret_ty },
    )?;
    cg.writeln(fn_hdr.asSlice())?;
    cg.indent();

    // Idempotent `~init()` / `~errinit()` guards & Move-receiver drop-flag
    let emitted_self_guard = false;
    if (cg.is_class_method) {
        const non_c_inst = isNonCInstanceClass(cg, class_name);
        if (std.mem.eql(u8, fn_raw_name, "__cp_deinit") && non_c_inst) {
            cg.writeln("if (self.__cp_dropped) return;")?;
            cg.writeln("self.__cp_dropped = true;")?;
            emitted_self_guard = true;
        } else if (std.mem.eql(u8, fn_raw_name, "__cp_errdeinit") && non_c_inst) {
            cg.writeln("if (self.__cp_errdropped) return;")?;
            cg.writeln("self.__cp_errdropped = true;")?;
            emitted_self_guard = true;
        }
        if (cg.current_receiver_mode == ReceiverMode.Move
            && !std.mem.eql(u8, fn_raw_name, "__cp_deinit")
            && !std.mem.eql(u8, fn_raw_name, "__cp_errdeinit"))
        {
            cg.writeln("var __self_moved = false; _ = &__self_moved;")?;
            const drop_body = buildDropCallSnippet(cg.alloc, "self")?;
            let dl = OwnedBytes.init(cg.alloc);
            dl.appendFmt("defer if (!__self_moved) {{ __self_moved = true; {s} }};", .{drop_body.asSlice()})?;
            cg.writeln(dl.asSlice())?;
            emitted_self_guard = true;
        }
    }

    // Mutable parameter local copies
    let mci: usize = 0;
    while (mci < mutable_copy_params.len) : (mci += 1) {
        const name = cg.strSlice(mutable_copy_params.items[mci]);
        const zn = cg.bindLocalZigName(name)?;
        let ml = OwnedBytes.init(cg.alloc);
        ml.appendFmt("var {s} = _cp_{s}; _ = &{s};", .{ zn.asSlice(), name, zn.asSlice() })?;
        cg.writeln(ml.asSlice())?;
    }

    // Move parameter drop-flags
    pi = 0;
    while (pi < pids.len) : (pi += 1) {
        const p = cg.pool.getParam(pids[pi]);
        const pname = cg.astIdentText(p.ident);
        if (p.is_move && !std.mem.eql(u8, pname, "_") && !std.mem.eql(u8, pname, "this")) {
            const zmn = cg.resolveLocalZigName(pname)?;
            cg.drop_flag_vars.put(pname, 1)?;
            let fl = OwnedBytes.init(cg.alloc);
            fl.appendFmt("var __{s}_moved = false; _ = &__{s}_moved;", .{ pname, pname })?;
            cg.writeln(fl.asSlice())?;
            const drop_body = buildDropCallSnippet(cg.alloc, zmn.asSlice())?;
            let dl = OwnedBytes.init(cg.alloc);
            dl.appendFmt("defer if (!__{s}_moved) {{ __{s}_moved = true; {s} }};", .{ pname, pname, drop_body.asSlice() })?;
            cg.writeln(dl.asSlice())?;
        }
    }

    // Function body emission into `current_case_content`
    cg.current_case_content.clear();
    if (is_fn_arena) {
        const aid = cg.nextTmp();
        let av = OwnedBytes.init(cg.alloc);
        av.appendFmt("__fn_arena_{d}", .{aid})?;
        let alv = OwnedBytes.init(cg.alloc);
        alv.appendFmt("__fn_alloc_{d}", .{aid})?;
        let ar_code = OwnedBytes.init(cg.alloc);
        ar_code.appendFmt(
            "var {s} = std.heap.ArenaAllocator.init(std.heap.page_allocator);\ndefer {s}.deinit();\nconst {s} = {s}.allocator(); _ = &{s};",
            .{ av.asSlice(), av.asSlice(), alv.asSlice(), av.asSlice(), alv.asSlice() },
        )?;
        cg.writeToCase(ar_code.asSlice())?;
        cg.arena_allocator_stack.push(cg.internStr(alv.asSlice())?)?;
    }

    // `@pre(cond)` contract assertions
    mi = 0;
    while (mi < metas.len) : (mi += 1) {
        const m = cg.pool.getMetaItem(metas[mi]);
        if (std.mem.eql(u8, cg.astIdentText(m.name), "pre")) {
            const margs = cg.pool.getIdSlice(m.args);
            if (margs.len > 0) {
                switch (cg.pool.getMetaArg(margs[0])) {
                    .Positional => |pe| {
                        const cond = emitExprToOwned(cg, pe)?;
                        let pl = OwnedBytes.init(cg.alloc);
                        pl.appendFmt("@import(\"std\").debug.assert({s});", .{cond.asSlice()})?;
                        cg.writeToCase(pl.asSlice())?;
                    },
                    else => {},
                }
            }
        }
    }

    // Hoist nested local `fn` trampolines first, then emit remaining statements
    let si: usize = 0;
    while (si < func.body.body.len) : (si += 1) {
        const st_id = cg.pool.getIdSlice(func.body.body)[si];
        switch (cg.pool.getStmt(st_id)) {
            .Func => emitStmt(cg, st_id)?,
            else => {},
        }
    }
    si = 0;
    while (si < func.body.body.len) : (si += 1) {
        const st_id = cg.pool.getIdSlice(func.body.body)[si];
        switch (cg.pool.getStmt(st_id)) {
            .Func => {},
            else => emitStmt(cg, st_id)?,
        }
    }
    if (is_fn_arena && cg.arena_allocator_stack.len > 0) {
        cg.arena_allocator_stack.len -= 1;
    }

    let body_copy = OwnedBytes.fromSlice(cg.alloc, cg.current_case_content.asSlice())?;
    cg.current_case_content.clear();

    // Discard unused `self` receiver and parameters to keep Zig 0.17 happy
    if (cg.is_class_method && !emitted_self_guard && !codeContainsWord(body_copy.asSlice(), "self") && !codeContainsWord(zig_ret_ty, "self")) {
        cg.writeln("_ = self;")?;
    }
    pi = 0;
    while (pi < func.params.len) : (pi += 1) {
        const p = cg.pool.getParam(cg.pool.getIdSlice(func.params)[pi]);
        const pname = cg.astIdentText(p.ident);
        if (p.is_comptime || std.mem.eql(u8, pname, "_")
            || (cg.is_class_method && (std.mem.eql(u8, pname, "this") || std.mem.eql(u8, pname, "self"))))
        {
            continue;
        }
        const zp_buf = if (rn := cg.param_shadow_renames.get(pname))
            OwnedBytes.fromSlice(cg.alloc, cg.strSlice(rn))?
        else
            cg.resolveLocalZigName(pname)?;
        const zp = zp_buf.asSlice();
        if (!codeContainsWord(body_copy.asSlice(), zp) && !codeContainsWord(zig_ret_ty, zp)) {
            let dl = OwnedBytes.init(cg.alloc);
            dl.appendFmt("_ = {s};", .{zp})?;
            cg.writeln(dl.asSlice())?;
        }
    }

    cg.param_shadow_renames.clearRetainingCapacity();
    cg.local_renames.clearRetainingCapacity();
    cg.output.pushStr(body_copy.asSlice())?;

    if (func.return_type != NO_NODE) {
        switch (cg.pool.getType(func.return_type)) {
            .ResultType => |rt| {
                const ok_void = rt.ok_ty != NO_NODE && switch (cg.pool.getType(rt.ok_ty)) {
                    .Void => true,
                    else => false,
                };
                if (!isNativeErrorUnionErr(cg, rt.err_ty)? && ok_void
                    && !std.mem.endsWith(u8, std.mem.trimEnd(u8, body_copy.asSlice(), " \t\r\n"), "return .{ .ok = {} };"))
                {
                    cg.writeln("return .{ .ok = {} };")?;
                }
            },
            else => {},
        }
    }

    cg.dedent();
    cg.writeln("}")?;
}

// ============================================================================
// Sync `main` Wrapper & Full CPS / BEAM Async State Machine Emission
// ============================================================================

fn emitSyncMainWrapper(cg: *Codegen, fn_id: FuncId, zig_name: []const u8): RaiiColError!void {
    const func = cg.pool.getFunc(fn_id);
    const rt_node = cg.rtSym("current_node_id")?;
    const rt_next = cg.rtSym("next_local_id")?;

    let ctx_l = OwnedBytes.init(cg.alloc);
    ctx_l.appendFmt(
        "const {s}_Context = struct {{ pc: u32 = 0, _self: PID = undefined, _parent: ?*anyopaque = null, _parent_fn: ?*const fn(*anyopaque) anyerror!void = null, arena: ?*std.heap.ArenaAllocator = null, received_msg: ?Message = null, received_sender: ?PID = null, await_result: ?Message = null }};\n",
        .{zig_name},
    )?;
    cg.writeln(ctx_l.asSlice())?;

    let init_l = OwnedBytes.init(cg.alloc);
    init_l.appendFmt(
        "pub fn {s}_init(arena: *std.heap.ArenaAllocator, parent: ?*anyopaque, parent_fn: ?*const fn(*anyopaque) anyerror!void) *{s}_Context {{\n" ++
        "    const ctx = arena.allocator().create({s}_Context) catch unreachable;\n" ++
        "    ctx.* = undefined; ctx.pc = 0; ctx._self = PID{{ .node_id = {s}, .local_id = {s} }}; {s} += 1; ctx.received_msg = null; ctx.received_sender = null; ctx.arena = arena; ctx._parent = parent; ctx._parent_fn = parent_fn;\n" ++
        "    return ctx;\n}}\n",
        .{ zig_name, zig_name, zig_name, rt_node.asSlice(), rt_next.asSlice(), rt_next.asSlice() },
    )?;
    cg.writeln(init_l.asSlice())?;

    cg.is_state_machine = false;
    cg.locals.clearRetainingCapacity();
    cg.local_renames.clearRetainingCapacity();
    cg.moved_vars.clearRetainingCapacity();
    cg.current_case_content.clear();
    cg.indent();
    const sids = cg.pool.getIdSlice(func.body.body);
    let i: usize = 0;
    while (i < sids.len) : (i += 1) {
        emitStmt(cg, sids[i])?;
    }
    let body_copy = OwnedBytes.fromSlice(cg.alloc, cg.current_case_content.asSlice())?;
    cg.current_case_content.clear();
    cg.dedent();

    let fn_hdr = OwnedBytes.init(cg.alloc);
    fn_hdr.appendFmt("\npub fn {s}(ptr: *anyopaque) anyerror!void {{", .{zig_name})?;
    cg.writeln(fn_hdr.asSlice())?;
    cg.indent();
    let cast_l = OwnedBytes.init(cg.alloc);
    cast_l.appendFmt("const ctx: *{s}_Context = @ptrCast(@alignCast(ptr));", .{zig_name})?;
    cg.writeln(cast_l.asSlice())?;
    cg.writeln("_ = &ctx;")?;
    cg.output.pushStr(body_copy.asSlice())?;
    let last_is_ret = sids.len > 0 && switch (cg.pool.getStmt(sids[sids.len - 1])) {
        .Return => true,
        else => false,
    };
    if (!last_is_ret) {
        cg.writeln("if (ctx._parent_fn) |pfn| { schedule(pfn, ctx._parent.?); }")?;
        cg.writeln("return;")?;
    }
    cg.dedent();
    cg.writeln("}")?;
}

fn emitAsyncStateMachineForClass(
    cg: *Codegen,
    fn_id: FuncId,
    class_name: ([]const u8)?,
): RaiiColError!void {
    const func = cg.pool.getFunc(fn_id);
    const zig_name_buf = resolveZigFnName(cg, func)?;
    const zig_name = zig_name_buf.asSlice();
    cg.is_state_machine = true;

    let ctx_name_buf = OwnedBytes.init(cg.alloc);
    if (c := class_name) {
        ctx_name_buf.appendFmt("{s}_{s}", .{ c, zig_name })?;
    } else {
        ctx_name_buf.appendSlice(zig_name)?;
    }
    const ctx_name = ctx_name_buf.asSlice();

    let ctx_hdr = OwnedBytes.init(cg.alloc);
    ctx_hdr.appendFmt(
        "const {s}_Context = struct {{ pc: u32 = 0, _self: PID = undefined, _parent: ?*anyopaque = null, _parent_fn: ?*const fn(*anyopaque) anyerror!void = null, arena: ?*std.heap.ArenaAllocator = null, received_msg: ?Message = null, received_sender: ?PID = null, await_result: ?Message = null,",
        .{ctx_name},
    )?;
    cg.writeln(ctx_hdr.asSlice())?;
    cg.indent();
    if (c := class_name) {
        if (cg.current_receiver_mode != ReceiverMode.Static) {
            let sl = OwnedBytes.init(cg.alloc);
            sl.appendFmt("self: *{s},", .{c})?;
            cg.writeln(sl.asSlice())?;
        }
    }

    cg.pc_counter = 0;
    cg.tmp_counter = 0;
    cg.cases.clear();
    cg.current_case_content.clear();
    cg.locals.clearRetainingCapacity();
    cg.local_renames.clearRetainingCapacity();
    cg.moved_vars.clearRetainingCapacity();

    if (c := class_name) {
        if (cg.current_receiver_mode != ReceiverMode.Static) {
            let st = OwnedBytes.init(cg.alloc);
            st.appendFmt("*{s}", .{c})?;
            cg.setLocalZigType("self", st.asSlice())?;
        }
    }
    const pids = cg.pool.getIdSlice(func.params);
    let pi: usize = 0;
    while (pi < pids.len) : (pi += 1) {
        const p = cg.pool.getParam(pids[pi]);
        const pname = cg.astIdentText(p.ident);
        if (std.mem.eql(u8, pname, "this") || std.mem.eql(u8, pname, "_")) continue;
        const mty = mapTypeToOwned(cg, p.ty)?;
        cg.setLocalZigType(cg.astIdentText(p.ident), mty.asSlice())?;
    }
    extractLocalsSimple(cg, func.body)?;
    emitContextLocalFields(cg)?;
    cg.dedent();
    cg.writeln("};\n")?;

    // Emit `<ctx_name>_init(...)`
    let init_params = OwnedBytes.fromSlice(
        cg.alloc,
        "arena: *std.heap.ArenaAllocator, parent: ?*anyopaque, parent_fn: ?*const fn(*anyopaque) anyerror!void",
    )?;
    if (c := class_name) {
        if (cg.current_receiver_mode != ReceiverMode.Static) {
            init_params.appendFmt(", self_arg: *{s}", .{c})?;
        }
    }
    pi = 0;
    while (pi < pids.len) : (pi += 1) {
        const p = cg.pool.getParam(pids[pi]);
        const pname = cg.astIdentText(p.ident);
        if (std.mem.eql(u8, pname, "this") || std.mem.eql(u8, pname, "_") || std.mem.eql(u8, pname, "self")) continue;
        const raw_t = mapTypeToOwned(cg, p.ty)?;
        const safe_t: []const u8 = if (std.mem.eql(u8, raw_t.asSlice(), "anytype")) "Message" else raw_t.asSlice();
        init_params.appendFmt(", arg_{s}: {s}", .{ cg.astIdentText(p.ident), safe_t })?;
    }

    const rt_node = cg.rtSym("current_node_id")?;
    const rt_next = cg.rtSym("next_local_id")?;
    let init_hdr = OwnedBytes.init(cg.alloc);
    init_hdr.appendFmt("pub fn {s}_init({s}) *{s}_Context {{", .{ ctx_name, init_params.asSlice(), ctx_name })?;
    cg.writeln(init_hdr.asSlice())?;
    let init_body = OwnedBytes.init(cg.alloc);
    init_body.appendFmt(
        "    const ctx = arena.allocator().create({s}_Context) catch unreachable;\n" ++
        "    ctx.* = undefined; ctx.pc = 0; ctx._self = PID{{ .node_id = {s}, .local_id = {s} }}; {s} += 1; ctx.received_msg = null; ctx.received_sender = null; ctx.arena = arena; ctx._parent = parent; ctx._parent_fn = parent_fn;",
        .{ ctx_name, rt_node.asSlice(), rt_next.asSlice(), rt_next.asSlice() },
    )?;
    cg.writeln(init_body.asSlice())?;
    if (cg.is_class_method) cg.writeln("    ctx.self = self_arg;")?;
    pi = 0;
    while (pi < pids.len) : (pi += 1) {
        const p = cg.pool.getParam(pids[pi]);
        const pname = cg.astIdentText(p.ident);
        if (std.mem.eql(u8, pname, "this") || std.mem.eql(u8, pname, "_") || std.mem.eql(u8, pname, "self")) continue;
        const esc_p = escapeZigIdent(cg.alloc, pname)?;
        let al = OwnedBytes.init(cg.alloc);
        al.appendFmt("    ctx.{s} = arg_{s};", .{ esc_p.asSlice(), pname })?;
        cg.writeln(al.asSlice())?;
    }
    cg.writeln("    return ctx;\n}\n")?;

    // Emit body statements into CPS cases
    const sids = cg.pool.getIdSlice(func.body.body);
    let si: usize = 0;
    while (si < sids.len) : (si += 1) {
        emitStmt(cg, sids[si])?;
    }
    if (std.mem.indexOf(u8, cg.current_case_content.asSlice(), "return;") == null) {
        cg.writeToCase("if (ctx._parent_fn) |pfn| { schedule(pfn, ctx._parent.?); }")?;
        cg.writeToCase("return;")?;
    }
    emitCurrentCase(cg)?;

    // Emit state machine switch loop
    if (cg.is_beam_mode && cg.is_main) {
        let l1 = OwnedBytes.init(cg.alloc);
        l1.appendFmt("\nexport fn {s}(ptr: *anyopaque) void {{ cp_main_internal(ptr) catch unreachable; }}", .{zig_name})?;
        cg.writeln(l1.asSlice())?;
        let l2 = OwnedBytes.init(cg.alloc);
        l2.appendFmt("fn {s}_internal(ptr: *anyopaque) anyerror!void {{", .{zig_name})?;
        cg.writeln(l2.asSlice())?;
    } else if (cg.is_beam_mode) {
        let l1 = OwnedBytes.init(cg.alloc);
        l1.appendFmt("\npub fn {s}(ptr: *anyopaque) anyerror!beam.Term {{", .{zig_name})?;
        cg.writeln(l1.asSlice())?;
    } else {
        let l1 = OwnedBytes.init(cg.alloc);
        l1.appendFmt("\npub fn {s}(ptr: *anyopaque) anyerror!void {{", .{zig_name})?;
        cg.writeln(l1.asSlice())?;
    }
    cg.indent();
    let cast_l = OwnedBytes.init(cg.alloc);
    cast_l.appendFmt("const ctx: *{s}_Context = @ptrCast(@alignCast(ptr));", .{ctx_name})?;
    cg.writeln(cast_l.asSlice())?;
    cg.writeln("while (true) { switch (ctx.pc) {")?;
    cg.indent();
    let ci: usize = 0;
    while (ci < cg.cases.len) : (ci += 1) {
        cg.output.pushStr(cg.strSlice(cg.cases.items[ci]))?;
    }
    if (cg.is_main) {
        cg.writeln("else => return,")?;
    } else if (cg.is_beam_mode) {
        cg.writeln("else => return beam.Beam.makeAtom(ctx.self.env.?, \"ok\"),")?;
    } else {
        cg.writeln("else => unreachable,")?;
    }
    cg.dedent();
    cg.writeln("} }")?;
    cg.dedent();
    cg.writeln("}")?;
    cg.is_state_machine = false;
}

// ============================================================================
// Private Helpers for Sync Function Signatures
// ============================================================================

fn computeSyncRetType(cg: *Codegen, func: Function): RaiiColError!OwnedBytes {
    if (func.return_type == NO_NODE) return OwnedBytes.fromSlice(cg.alloc, "void");
    switch (cg.pool.getType(func.return_type)) {
        .Ref => |rid| {
            const rsym = cg.astIdentText(rid);
            const gp_ids = cg.pool.getIdSlice(func.generic_params);
            let is_gp = false;
            let gi: usize = 0;
            while (gi < gp_ids.len) : (gi += 1) {
                switch (cg.pool.getGenericParam(gp_ids[gi])) {
                    .Type => |gt| {
                        if (std.mem.eql(u8, cg.astIdentText(gt.ident), rsym)) {
                            is_gp = true;
                            break;
                        }
                    },
                    else => {},
                }
            }
            if (is_gp) {
                const pids = cg.pool.getIdSlice(func.params);
                let pi: usize = 0;
                while (pi < pids.len) : (pi += 1) {
                    const p = cg.pool.getParam(pids[pi]);
                    if (p.ty != NO_NODE) {
                        switch (cg.pool.getType(p.ty)) {
                            .Ref => |pid| {
                                if (std.mem.eql(u8, cg.astIdentText(pid), rsym)) {
                                    let out = OwnedBytes.init(cg.alloc);
                                    out.appendFmt("@TypeOf({s})", .{cg.astIdentText(p.ident)})?;
                                    return out;
                                }
                            },
                            else => {},
                        }
                    }
                }
            }
        },
        else => {},
    }
    return mapTypeToOwned(cg, func.return_type);
}

fn computeSelfParamType(cg: *Codegen, func: Function, c: []const u8): RaiiColError!OwnedBytes {
    let is_generic = false;
    if (cid := cg.class_defs.get(c)) {
        is_generic = !cg.pool.getClass(cid).generic_params.isEmpty();
    }
    const is_enum = cg.enum_defs.contains(c);
    let is_pure_enum = false;
    if (en_id := cg.enum_defs.get(c)) {
        const vids = cg.pool.getIdSlice(cg.pool.getEnum(en_id).variants);
        is_pure_enum = true;
        let vi: usize = 0;
        while (vi < vids.len) : (vi += 1) {
            const v = cg.pool.getEnumVariant(vids[vi]);
            if (v.fields != null || v.tuple_type != NO_NODE || v.from_err != null) {
                is_pure_enum = false;
                break;
            }
        }
    }
    const is_val = is_enum || cg.value_classes.contains(c) || is_generic || std.mem.eql(u8, c, "@This()");
    const type_name: []const u8 = if (is_generic || std.mem.eql(u8, c, "@This()")) "@This()" else c;
    const needs_const_ptr_self = !is_pure_enum
        && cg.current_receiver_mode == ReceiverMode.ReadOnly
        && func.return_type != NO_NODE
        && returnsBorrowedViewInCtx(cg, func.return_type, c);

    let out = OwnedBytes.init(cg.alloc);
    const pids = cg.pool.getIdSlice(func.params);
    if (pids.len > 0) {
        const first = cg.pool.getParam(pids[0]);
        const fname = cg.astIdentText(first.ident);
        const is_recv = std.mem.eql(u8, fname, "this")
            || std.mem.eql(u8, fname, "self")
            || (std.mem.eql(u8, fname, "_") && isReceiverParamType(cg, first.ty, c));
        if (is_recv) {
            const explicit_mut_ptr = first.is_mut || (first.ty != NO_NODE && switch (cg.pool.getType(first.ty)) {
                .BorrowType => |bt| bt.is_mut,
                .RawPtr => true,
                else => false,
            });
            const explicit_const_ptr = first.ty != NO_NODE && switch (cg.pool.getType(first.ty)) {
                .BorrowType => |bt| !bt.is_mut,
                else => false,
            };
            if (explicit_mut_ptr) {
                out.appendFmt("*{s}", .{type_name})?;
                return out;
            }
            if (explicit_const_ptr) {
                out.appendFmt("*const {s}", .{type_name})?;
                return out;
            }
        }
    }
    if (is_val && !needs_const_ptr_self && cg.current_receiver_mode == ReceiverMode.ReadOnly) {
        out.appendSlice(type_name)?;
    } else if (cg.current_receiver_mode == ReceiverMode.ReadOnly) {
        out.appendFmt("*const {s}", .{type_name})?;
    } else {
        out.appendFmt("*{s}", .{type_name})?;
    }
    return out;
}

fn paramListHasName(cg: *Codegen, pids: []const u32, name: []const u8): bool {
    let i: usize = 0;
    while (i < pids.len) : (i += 1) {
        if (std.mem.eql(u8, cg.astIdentText(cg.pool.getParam(pids[i]).ident), name)) return true;
    }
    return false;
}

fn paramListHasNameOrGeneric(cg: *Codegen, pids: []const u32, name: []const u8): bool {
    if (paramListHasName(cg, pids, name)) return true;
    let i: usize = 0;
    while (i < pids.len) : (i += 1) {
        const ty = cg.pool.getParam(pids[i]).ty;
        if (ty == NO_NODE) continue;
        switch (cg.pool.getType(ty)) {
            .Ref => |id| { if (std.mem.eql(u8, cg.astIdentText(id), name)) return true; },
            .BorrowType => |bt| {
                if (bt.inner != NO_NODE) {
                    switch (cg.pool.getType(bt.inner)) {
                        .Ref => |id| { if (std.mem.eql(u8, cg.astIdentText(id), name)) return true; },
                        else => {},
                    }
                }
            },
            .RawPtr => |rp| {
                if (rp.inner != NO_NODE) {
                    switch (cg.pool.getType(rp.inner)) {
                        .Ref => |id| { if (std.mem.eql(u8, cg.astIdentText(id), name)) return true; },
                        else => {},
                    }
                }
            },
            else => {},
        }
    }
    return false;
}

fn isGenericTypeParamName(cg: *Codegen, gp_ids: []const u32, name: []const u8): bool {
    let i: usize = 0;
    while (i < gp_ids.len) : (i += 1) {
        switch (cg.pool.getGenericParam(gp_ids[i])) {
            .Type => |gt| { if (std.mem.eql(u8, cg.astIdentText(gt.ident), name)) return true; },
            else => {},
        }
    }
    return false;
}

fn mapSyncParamType(cg: *Codegen, ty_id: TypeId, is_mut: bool, gp_ids: []const u32): RaiiColError!OwnedBytes {
    if (ty_id == NO_NODE) return OwnedBytes.fromSlice(cg.alloc, "anytype");
    switch (cg.pool.getType(ty_id)) {
        .Ref => |id| {
            const sym = cg.astIdentText(id);
            if (cg.trait_defs.contains(sym) || isGenericTypeParamName(cg, gp_ids, sym)) {
                return OwnedBytes.fromSlice(cg.alloc, "anytype");
            }
        },
        .BorrowType => |bt| {
            if (bt.inner != NO_NODE) {
                switch (cg.pool.getType(bt.inner)) {
                    .Ref => |id| {
                        const sym = cg.astIdentText(id);
                        if (cg.trait_defs.contains(sym) || isGenericTypeParamName(cg, gp_ids, sym)) {
                            return OwnedBytes.fromSlice(cg.alloc, "anytype");
                        }
                    },
                    else => {},
                }
            }
        },
        .CStr => return OwnedBytes.fromSlice(cg.alloc, if (is_mut) "[*:0]u8" else "[*:0]const u8"),
        else => {},
    }
    return mapTypeToOwned(cg, ty_id);
}

fn isNonCInstanceClass(cg: *Codegen, class_name: ([]const u8)?): bool {
    if (c := class_name) {
        if (cid := cg.class_defs.get(c)) {
            const cls = cg.pool.getClass(cid);
            if (cls.is_union || cls.is_static) return false;
            const metas = cg.pool.getIdSlice(cls.meta);
            let i: usize = 0;
            while (i < metas.len) : (i += 1) {
                const mn = cg.astIdentText(cg.pool.getMetaItem(metas[i]).name);
                if (std.mem.eql(u8, mn, "extern")
                    || std.mem.eql(u8, mn, "c")
                    || std.mem.eql(u8, mn, "fix")
                    || std.mem.eql(u8, mn, "packed")
                    || std.mem.eql(u8, mn, "opaque"))
                {
                    return false;
                }
            }
            return true;
        }
    }
    return false;
}
