// cpc_cp/src/codegen/borrow_raii.cp
// Deterministic RAII lifecycle emission (`~init()` / `~errinit()`), drop-flag move tracking
// (`var __x_moved = false; defer if (!__x_moved) { __x_moved = true; ... }`),
// optional-capture rvalue RAII deinit, scope drop emission, and borrow/type classification predicates.
// Source parity: `cpc/src/codegen/borrow.rs` + `cpc/src/codegen/stmt.rs` RAII helpers.

import std from "std";
import { OwnedBytes, RaiiColError } from "cap:col";
import { NO_NODE } from "../span.cp";
import {
    TypeId, TypeNode, ExprId, MemberExpr,
} from "../ast.cp";
import { Codegen } from "./state.cp";
import {
    splitBeforeGenericOrCall, resolveTypeAliasSym,
    typeHasRelease, typeHasErrRelease, isRawPtrOrBorrowType,
    currentFnReturnsErrorUnion, buildDropCallSnippet, buildErrDropCallSnippet,
    isExplicitPtrType,
} from "./types_meta.cp";

// ============================================================================
// RAII Move-Source & Optional-Capture Rvalue Classification
// ============================================================================

pub struct CaptureRaiiFlags {
    pub needs_drop: bool = false,
    pub needs_err_drop: bool = false,
}

/// Extracts the moved identifier name when `expr_id` transfers ownership of a local RAII value
/// (`x`, `move x`, `x?`, `x!`, `x ?? fallback`, `x catch ...`).
pub fn extractRaiiMoveSource(cg: *Codegen, expr_id: ExprId): ([]const u8)? {
    let cur = expr_id;
    let depth: usize = 0;
    while (cur != NO_NODE && depth < 16) : (depth += 1) {
        switch (cg.pool.getExpr(cur)) {
            .Ident => |id| {
                const sym = cg.astIdentText(id);
                if (std.mem.eql(u8, sym, "this")
                    || std.mem.eql(u8, sym, "_")
                    || std.mem.eql(u8, sym, "self")
                    || std.mem.eql(u8, sym, "null")
                    || std.mem.eql(u8, sym, "undefined")
                    || std.mem.eql(u8, sym, "true")
                    || std.mem.eql(u8, sym, "false"))
                {
                    return null;
                }
                return sym;
            },
            .Move => |inner| { cur = inner; },
            .Question => |inner| { cur = inner; },
            .Unwrap => |inner| { cur = inner; },
            .QuestionFallback => |qf| { cur = qf.expr; },
            .NullCoalesce => |nc| { cur = nc.left; },
            .Catch => |cid| { cur = cg.pool.getCatchExpr(cid).expr; },
            else => return null,
        }
    }
    return null;
}

/// Determines whether an `if (v := expr)` or `while (v := expr)` capture owns a fresh rvalue
/// RAII resource that requires automatic `~init()` / `~errinit()` cleanup on branch exit.
pub fn captureNeedsRaiiDrop(
    cg: *Codegen,
    test_expr: ExprId,
    cap_sym: []const u8,
    is_ptr_capture: bool,
    raw_test_cp_ty: TypeId,
    unwrapped_ty: TypeId,
): RaiiColError!CaptureRaiiFlags {
    if (cg.is_state_machine || is_ptr_capture || std.mem.eql(u8, cap_sym, "_")) {
        return CaptureRaiiFlags{ needs_drop: false, needs_err_drop: false };
    }
    if (isRawPtrOrBorrowType(cg, raw_test_cp_ty) || isRawPtrOrBorrowType(cg, unwrapped_ty)) {
        return CaptureRaiiFlags{ needs_drop: false, needs_err_drop: false };
    }
    let is_explicit_move = false;
    let is_field_or_elem_read = false;
    let is_plain_ident_read = false;
    if (test_expr != NO_NODE) {
        switch (cg.pool.getExpr(test_expr)) {
            .Move => { is_explicit_move = true; },
            .Member, .Index, .Deref => { is_field_or_elem_read = true; },
            .Ident => { is_plain_ident_read = true; },
            else => {},
        }
    }
    if (!is_explicit_move && (is_field_or_elem_read || is_plain_ident_read)) {
        return CaptureRaiiFlags{ needs_drop: false, needs_err_drop: false };
    }
    const needs_drop = typeHasRelease(cg, unwrapped_ty);
    const needs_err_drop = currentFnReturnsErrorUnion(cg)? && typeHasErrRelease(cg, unwrapped_ty);
    return CaptureRaiiFlags{ needs_drop: needs_drop, needs_err_drop: needs_err_drop };
}

// ============================================================================
// Drop-Flag RAII Defer / Errdefer Emission (`~init()` & `~errinit()`)
// ============================================================================

/// Emits drop-flag tracking and `defer` / `errdefer` RAII teardown for a local variable.
/// Matches `var __x_moved = false; _ = &__x_moved; defer if (!__x_moved) { __x_moved = true; ... };`.
pub fn emitVarRaiiDeferImpl(cg: *Codegen, var_name: []const u8, ty_id: TypeId): RaiiColError!void {
    if (var_name.len > 0 && !std.mem.eql(u8, var_name, "_")) {
        * = cg.drop_flag_vars.remove(var_name);
    }
    if (cg.is_state_machine || var_name.len == 0 || std.mem.eql(u8, var_name, "_")) return;
    if (isRawPtrOrBorrowType(cg, ty_id)) return;

    const needs_drop = typeHasRelease(cg, ty_id);
    const needs_err_drop = currentFnReturnsErrorUnion(cg)? && typeHasErrRelease(cg, ty_id);
    if (!needs_drop && !needs_err_drop) return;

    const zig_var = cg.resolveLocalZigName(var_name)?;
    const zig_var_s = zig_var.asSlice();
    cg.drop_flag_vars.put(var_name, 1)?;
    cg.markOwnedRaii(var_name)?;

    let flag_line = OwnedBytes.init(cg.alloc);
    flag_line.appendFmt("var __{s}_moved = false; _ = &__{s}_moved;", .{ var_name, var_name })?;
    cg.writeToCase(flag_line.asSlice())?;

    if (needs_drop) {
        const drop_body = buildDropCallSnippet(cg.alloc, zig_var_s)?;
        let defer_line = OwnedBytes.init(cg.alloc);
        defer_line.appendFmt(
            "defer if (!__{s}_moved) {{ __{s}_moved = true; {s} }};",
            .{ var_name, var_name, drop_body.asSlice() },
        )?;
        cg.writeToCase(defer_line.asSlice())?;
    }

    if (needs_err_drop) {
        const err_drop_body = buildErrDropCallSnippet(cg.alloc, zig_var_s)?;
        let err_line = OwnedBytes.init(cg.alloc);
        if (needs_drop) {
            err_line.appendFmt(
                "errdefer if (!__{s}_moved) {{ {s} }};",
                .{ var_name, err_drop_body.asSlice() },
            )?;
        } else {
            err_line.appendFmt(
                "errdefer if (!__{s}_moved) {{ __{s}_moved = true; {s} }};",
                .{ var_name, var_name, err_drop_body.asSlice() },
            )?;
        }
        cg.writeToCase(err_line.asSlice())?;
    }
}

/// Emits optional-capture rvalue RAII deinit (`if (v := makeOwned())` / `while (v := nextOwned())`).
pub fn emitCaptureRaiiDeinitImpl(cg: *Codegen, cap_name: []const u8, ty_id: TypeId): RaiiColError!void {
    if (cg.is_state_machine || cap_name.len == 0 || std.mem.eql(u8, cap_name, "_")) return;
    if (isRawPtrOrBorrowType(cg, ty_id)) return;
    const needs_drop = typeHasRelease(cg, ty_id);
    const needs_err_drop = currentFnReturnsErrorUnion(cg)? && typeHasErrRelease(cg, ty_id);
    if (!needs_drop && !needs_err_drop) return;
    const cap_zig = cg.resolveLocalZigName(cap_name)?;
    emitCaptureRaiiDeinitFull(cg, cap_name, cap_zig.asSlice(), null, needs_drop, needs_err_drop)?;
}

/// Full capture RAII emitter supporting optional mutable shadow binding (`var cap = __cp_cap_N;`).
pub fn emitCaptureRaiiDeinitFull(
    cg: *Codegen,
    cap_sym: []const u8,
    cap_zig: []const u8,
    cap_tmp: ([]const u8)?,
    needs_drop: bool,
    needs_err_drop: bool,
): RaiiColError!void {
    if (tmp := cap_tmp) {
        let bind_line = OwnedBytes.init(cg.alloc);
        bind_line.appendFmt("var {s} = {s};", .{ cap_zig, tmp })?;
        cg.writeToCase(bind_line.asSlice())?;
        let use_line = OwnedBytes.init(cg.alloc);
        use_line.appendFmt("_ = &{s};", .{cap_zig})?;
        cg.writeToCase(use_line.asSlice())?;
    }
    cg.drop_flag_vars.put(cap_sym, 1)?;
    cg.markOwnedRaii(cap_sym)?;

    let flag_line = OwnedBytes.init(cg.alloc);
    flag_line.appendFmt("var __{s}_moved = false; _ = &__{s}_moved;", .{ cap_sym, cap_sym })?;
    cg.writeToCase(flag_line.asSlice())?;

    if (needs_drop) {
        const drop_body = buildDropCallSnippet(cg.alloc, cap_zig)?;
        let defer_line = OwnedBytes.init(cg.alloc);
        defer_line.appendFmt(
            "defer if (!__{s}_moved) {{ __{s}_moved = true; {s} }};",
            .{ cap_sym, cap_sym, drop_body.asSlice() },
        )?;
        cg.writeToCase(defer_line.asSlice())?;
    }

    if (needs_err_drop) {
        const err_drop_body = buildErrDropCallSnippet(cg.alloc, cap_zig)?;
        let err_line = OwnedBytes.init(cg.alloc);
        if (needs_drop) {
            err_line.appendFmt(
                "errdefer if (!__{s}_moved) {{ {s} }};",
                .{ cap_sym, err_drop_body.asSlice() },
            )?;
        } else {
            err_line.appendFmt(
                "errdefer if (!__{s}_moved) {{ __{s}_moved = true; {s} }};",
                .{ cap_sym, cap_sym, err_drop_body.asSlice() },
            )?;
        }
        cg.writeToCase(err_line.asSlice())?;
    }
}

/// Marks a local variable's drop flag as moved (`__x_moved = true;`) when ownership transfers.
pub fn emitMoveDropFlag(cg: *Codegen, src_sym: []const u8): RaiiColError!void {
    if (cg.is_state_machine) return;
    if (!cg.drop_flag_vars.contains(src_sym)) return;
    let line = OwnedBytes.init(cg.alloc);
    line.appendFmt("__{s}_moved = true;", .{src_sym})?;
    cg.writeToCase(line.asSlice())?;
}

/// Emits scope-exit cleanup for owned RAII variables in the top lexical frame when needed
/// (non-defer fallback for state-machine scopes, and cleans up `drop_flag_vars` for popped locals).
pub fn emitScopeDropsImpl(cg: *Codegen): RaiiColError!void {
    if (cg.scope_frames.len == 0) return;
    const frame = cg.scope_frames.items[cg.scope_frames.len - 1];
    if (cg.is_state_machine) {
        // State-machine frames cannot rely on Zig lexical `defer` across yield points,
        // so emit explicit reverse-order teardown for owned RAII variables in this frame.
        let idx = cg.scope_undo.len;
        while (idx > (frame.undo_start as usize)) {
            idx -= 1;
            const entry = cg.scope_undo.items[idx];
            if (entry.kind == .OwnedRaiiVar && !entry.had_prev) {
                const name = cg.strSlice(entry.name);
                if (!cg.isMoved(name)) {
                    const esc = cg.resolveLocalZigName(name)?;
                    let field_expr = OwnedBytes.init(cg.alloc);
                    field_expr.appendSlice("ctx.")?;
                    field_expr.appendSlice(esc.asSlice())?;
                    const drop_body = buildDropCallSnippet(cg.alloc, field_expr.asSlice())?;
                    let stmt_line = OwnedBytes.init(cg.alloc);
                    stmt_line.appendFmt("{{ {s} }}", .{drop_body.asSlice()})?;
                    cg.writeToCase(stmt_line.asSlice())?;
                }
            }
        }
    } else {
        // For non-state-machine scopes, Zig `defer` handles actual runtime drops in LIFO order;
        // remove drop-flag entries belonging exclusively to the exiting lexical scope.
        let idx = cg.scope_undo.len;
        while (idx > (frame.undo_start as usize)) {
            idx -= 1;
            const entry = cg.scope_undo.items[idx];
            if (entry.kind == .OwnedRaiiVar && !entry.had_prev) {
                const name = cg.strSlice(entry.name);
                * = cg.drop_flag_vars.remove(name);
            }
        }
    }
}

// ============================================================================
// Heap / Pointer / Scalar / Builtin Type Predicates (`borrow.rs` 1:1)
// ============================================================================

pub fn isImplicitZigHeapPtrType(cg: *Codegen, ty_id: TypeId): bool {
    if (isExplicitPtrType(cg, ty_id)) return false;
    return isZigHeapPtrType(cg, ty_id);
}

pub fn isZigHeapPtrType(cg: *Codegen, ty_id: TypeId): bool {
    if (ty_id == NO_NODE) return false;
    switch (cg.pool.getType(ty_id)) {
        .Map, .Dict, .Set, .BorrowType, .RawPtr => return true,
        .Ref => |cid| {
            const raw_sym = cg.astIdentText(cid);
            const resolved_sym = resolveTypeAliasSym(cg, raw_sym);
            const base_name = splitBeforeGenericOrCall(resolved_sym);
            if (cg.ref_classes.contains(raw_sym)
                || cg.ref_classes.contains(resolved_sym)
                || cg.ref_classes.contains(base_name)
                || cg.value_classes.contains(raw_sym)
                || cg.value_classes.contains(resolved_sym)
                || cg.value_classes.contains(base_name)
                || cg.enum_defs.contains(raw_sym)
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
                    || std.mem.eql(u8, base_name, "BTreeSet")
                    || std.mem.eql(u8, base_name, "HashMap")
                    || std.mem.eql(u8, base_name, "HashSet")))
            {
                return true;
            }
            const cls_opt = cg.class_defs.get(raw_sym)
                orelse cg.class_defs.get(resolved_sym)
                orelse cg.class_defs.get(base_name);
            if (cls_id := cls_opt) {
                const cls = cg.pool.getClass(cls_id);
                return !cls.is_ref && !cls.is_union && cls.generic_params.isEmpty();
            }
            return false;
        },
        else => return false,
    }
}

pub fn typeRefDepth(cg: *Codegen, ty_id: TypeId): usize {
    if (ty_id == NO_NODE) return 0;
    switch (cg.pool.getType(ty_id)) {
        .BorrowType => |bt| {
            if (bt.inner != NO_NODE) {
                switch (cg.pool.getType(bt.inner)) {
                    .Array => |elem| return 1 + typeRefDepth(cg, elem),
                    .FixedArray => |fa| return 1 + typeRefDepth(cg, fa.elem),
                    .SentinelSlice => |ss| return 1 + typeRefDepth(cg, ss.inner),
                    else => {},
                }
            }
            return 1 + typeRefDepth(cg, bt.inner);
        },
        .Array => |elem| return 1 + typeRefDepth(cg, elem),
        .FixedArray => |fa| return 1 + typeRefDepth(cg, fa.elem),
        .SentinelSlice => |ss| return 1 + typeRefDepth(cg, ss.inner),
        .RawPtr => |rp| return rp.depth + typeRefDepth(cg, rp.inner),
        .ManyRawPtr => |inner| return 1 + typeRefDepth(cg, inner),
        .CPtr => |inner| return 1 + typeRefDepth(cg, inner),
        .SentinelPtr => |sp| return 1 + typeRefDepth(cg, sp.inner),
        .Optional => |inner| return typeRefDepth(cg, inner),
        .ErrorUnion => |inner| return typeRefDepth(cg, inner),
        .ResultType => |rt| return typeRefDepth(cg, rt.ok_ty),
        .String => return 1,
        else => return 0,
    }
}

pub fn isFfiOpaqueOrRawPtrBorrow(cg: *Codegen, ty_id: TypeId): bool {
    if (ty_id == NO_NODE) return false;
    let cur = ty_id;
    switch (cg.pool.getType(cur)) {
        .Optional => |inner| { cur = inner; },
        .ErrorUnion => |inner| { cur = inner; },
        else => {},
    }
    if (cur == NO_NODE) return false;
    switch (cg.pool.getType(cur)) {
        .RawPtr, .ManyRawPtr, .CPtr, .SentinelPtr, .Any, .USize => return true,
        .BorrowType => |bt| {
            if (bt.inner == NO_NODE) return false;
            switch (cg.pool.getType(bt.inner)) {
                .Any => return true,
                .Ref => |id| {
                    const sym = cg.astIdentText(id);
                    if (std.mem.eql(u8, sym, "anyopaque")
                        || std.mem.eql(u8, sym, "any")
                        || std.mem.startsWith(u8, sym, "c."))
                    {
                        return true;
                    }
                    if (cid := cg.class_defs.get(sym)) {
                        const cls = cg.pool.getClass(cid);
                        const metas = cg.pool.getIdSlice(cls.meta);
                        let i: usize = 0;
                        while (i < metas.len) : (i += 1) {
                            const mn = cg.astIdentText(cg.pool.getMetaItem(metas[i]).name);
                            if (std.mem.eql(u8, mn, "opaque")
                                || std.mem.eql(u8, mn, "extern")
                                || std.mem.eql(u8, mn, "c"))
                            {
                                return true;
                            }
                        }
                    }
                    return false;
                },
                else => return false,
            }
        },
        else => return false,
    }
}

pub fn isAllocatorType(cg: *Codegen, ty_id: TypeId): bool {
    if (ty_id == NO_NODE) return false;
    switch (cg.pool.getType(ty_id)) {
        .Ref => |id| {
            const sym = cg.astIdentText(id);
            return std.mem.eql(u8, sym, "Allocator")
                || std.mem.eql(u8, sym, "std.mem.Allocator")
                || std.mem.endsWith(u8, sym, ".Allocator");
        },
        .BorrowType => |bt| return isAllocatorType(cg, bt.inner),
        .RawPtr => |rp| return isAllocatorType(cg, rp.inner),
        .Optional => |inner| return isAllocatorType(cg, inner),
        .ErrorUnion => |inner| return isAllocatorType(cg, inner),
        else => return false,
    }
}

pub fn isScalarPrimitiveType(cg: *Codegen, ty_id: TypeId): bool {
    if (ty_id == NO_NODE) return false;
    switch (cg.pool.getType(ty_id)) {
        .U8, .I8, .U16, .I16, .I32, .U32, .I64, .U64,
        .I128, .U128, .ISize, .USize, .F32, .F64, .Bool, .Void => return true,
        else => return false,
    }
}

pub fn isEnumOrScalarValueParam(cg: *Codegen, ty_id: TypeId): bool {
    if (ty_id == NO_NODE) return false;
    if (isScalarPrimitiveType(cg, ty_id)) return true;
    switch (cg.pool.getType(ty_id)) {
        .Ref => |id| {
            const sym = cg.astIdentText(id);
            if (cg.enum_defs.contains(sym)) return true;
            if (cid := cg.class_defs.get(sym)) {
                const cls = cg.pool.getClass(cid);
                const metas = cg.pool.getIdSlice(cls.meta);
                let i: usize = 0;
                while (i < metas.len) : (i += 1) {
                    const mn = cg.astIdentText(cg.pool.getMetaItem(metas[i]).name);
                    if (std.mem.eql(u8, mn, "c")
                        || std.mem.eql(u8, mn, "extern")
                        || std.mem.eql(u8, mn, "opaque"))
                    {
                        return true;
                    }
                }
            }
            if (ta_id := cg.type_aliases.get(sym)) {
                const target = cg.pool.getTypeAlias(ta_id).target_ty;
                if (isScalarPrimitiveType(cg, target)) return true;
                if (target != NO_NODE) {
                    switch (cg.pool.getType(target)) {
                        .Ref => |aid| return cg.enum_defs.contains(cg.astIdentText(aid)),
                        else => {},
                    }
                }
            }
            return false;
        },
        .Optional => |inner| return isEnumOrScalarValueParam(cg, inner),
        else => return false,
    }
}

pub fn isAllocatingMemberCall(cg: *Codegen, mem: MemberExpr): bool {
    const p = cg.astIdentText(mem.prop);
    const names: [12]([]const u8) = [
        "alloc", "allocSentinel", "alignedAlloc", "dupe", "dupeZ", "realloc",
        "create", "allocPrint", "allocPrintZ", "toOwnedSlice", "toOwnedSliceSentinel", "clone",
    ];
    let i: usize = 0;
    while (i < names.len) : (i += 1) {
        if (std.mem.eql(u8, p, names[i])) return true;
    }
    return false;
}

pub fn isSlicePassthroughMemberCall(prop_name: []const u8): bool {
    const names: [14]([]const u8) = [
        "trim", "trimLeft", "trimRight", "trimStart", "trimEnd",
        "sliceTo", "span", "asBytes", "bytesAsSlice", "sliceAsBytes",
        "dirname", "basename", "extension", "stem",
    ];
    let i: usize = 0;
    while (i < names.len) : (i += 1) {
        if (std.mem.eql(u8, prop_name, names[i])) return true;
    }
    return false;
}

pub fn isStructSliceOrPtrField(cg: *Codegen, param_ty: TypeId, field_name: []const u8): bool {
    let cur = param_ty;
    while (cur != NO_NODE) {
        switch (cg.pool.getType(cur)) {
            .BorrowType => |bt| { cur = bt.inner; },
            .RawPtr => |rp| { cur = rp.inner; },
            .Optional => |inner| { cur = inner; },
            else => break,
        }
    }
    if (cur == NO_NODE) return false;
    const struct_name = switch (cg.pool.getType(cur)) {
        .Ref => |id| cg.astIdentText(id),
        else => return false,
    };
    const cid_opt = cg.class_defs.get(struct_name);
    if (cid := cid_opt) {
        const cls = cg.pool.getClass(cid);
        const fids = cg.pool.getIdSlice(cls.fields);
        let i: usize = 0;
        while (i < fids.len) : (i += 1) {
            const f = cg.pool.getField(fids[i]);
            if (std.mem.eql(u8, cg.astIdentText(f.ident), field_name)) {
                let fty = f.ty;
                if (fty != NO_NODE) {
                    switch (cg.pool.getType(fty)) {
                        .Optional => |inner| { fty = inner; },
                        else => {},
                    }
                }
                if (isAllocatorType(cg, fty)
                    || isFfiOpaqueOrRawPtrBorrow(cg, fty)
                    || isEnumOrScalarValueParam(cg, fty))
                {
                    return true;
                }
                if (fty != NO_NODE) {
                    switch (cg.pool.getType(fty)) {
                        .String, .Array, .RawPtr, .ManyRawPtr, .CPtr, .SentinelPtr => return true,
                        .BorrowType => |bt| {
                            if (bt.inner != NO_NODE) {
                                switch (cg.pool.getType(bt.inner)) {
                                    .Array, .String => return true,
                                    else => {},
                                }
                            }
                        },
                        else => {},
                    }
                }
                return false;
            }
        }
    }
    return false;
}

pub fn isBuiltinTypeName(name: []const u8): bool {
    const names: [28]([]const u8) = [
        "bool", "void", "noreturn", "type", "anyerror", "anyopaque", "anytype",
        "comptime_int", "comptime_float", "usize", "isize",
        "f16", "f32", "f64", "f80", "f128",
        "c_char", "c_short", "c_ushort", "c_int", "c_uint",
        "c_long", "c_ulong", "c_longlong", "c_ulonglong", "c_longdouble",
        "string", "number",
    ];
    let i: usize = 0;
    while (i < names.len) : (i += 1) {
        if (std.mem.eql(u8, name, names[i])) return true;
    }
    if (name.len > 1 && (name[0] == 'u' || name[0] == 'i')) {
        let j: usize = 1;
        while (j < name.len) : (j += 1) {
            if (name[j] < '0' || name[j] > '9') return false;
        }
        return true;
    }
    return false;
}
