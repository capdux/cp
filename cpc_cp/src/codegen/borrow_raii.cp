// cpc_cp/src/codegen/borrow_raii.cp
// Deterministic RAII lifecycle emission (`~init()` / `~errinit()`), drop-flag move tracking
// (`var __x_moved = false; defer if (!__x_moved) { __x_moved = true; ... }`),
// optional-capture rvalue RAII deinit, scope drop emission, and borrow/type classification predicates.
// Source parity: `cpc/src/codegen/borrow.rs` + `cpc/src/codegen/stmt.rs` RAII helpers.

import std from "std";
import { OwnedBytes, ManagedStringMap, RaiiColError } from "cap:col";
import { NO_NODE } from "../span.cp";
import {
    IdRange, BlockStmt, StmtId, TypeId, TypeNode, ExprId, FuncId, MemberExpr, BinaryOp,
} from "../ast.cp";
import { Codegen } from "./state.cp";
import {
    splitBeforeGenericOrCall, resolveTypeAliasSym,
    typeHasRelease, typeHasErrRelease, isRawPtrOrBorrowType,
    currentFnReturnsErrorUnion, buildDropCallSnippet, buildErrDropCallSnippet,
    isExplicitPtrType,
} from "./types_meta.cp";
import { inferCpType } from "./types_infer.cp";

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

fn isKnownContainerTypeForAccessor(cg: *Codegen, ty_id: TypeId): bool {
    let cur = ty_id;
    let hops: usize = 0;
    while (cur != NO_NODE && hops < 12) : (hops += 1) {
        switch (cg.pool.getType(cur)) {
            .BorrowType => |bt| { cur = bt.inner; },
            .RawPtr => |rp| { cur = rp.inner; },
            .Shared => |inner| { cur = inner; },
            .Optional => |inner| { cur = inner; },
            .Map, .Dict, .Set, .Array, .FixedArray => return true,
            .Ref => |id| {
                const base = splitBeforeGenericOrCall(cg.astIdentText(id));
                if (std.mem.eql(u8, base, "ManagedVec")
                    || std.mem.eql(u8, base, "ManagedStringMap")
                    || std.mem.eql(u8, base, "ManagedMap")
                    || std.mem.eql(u8, base, "ManagedHashMap")
                    || std.mem.eql(u8, base, "ManagedSet")
                    || std.mem.eql(u8, base, "CpVec")
                    || std.mem.eql(u8, base, "Vec")
                    || std.mem.eql(u8, base, "VecDeque")
                    || std.mem.eql(u8, base, "BinaryHeap")
                    || std.mem.eql(u8, base, "BTreeMap")
                    || std.mem.eql(u8, base, "RingBuf")
                    || std.mem.eql(u8, base, "SmallVec")
                    || std.mem.eql(u8, base, "ArrayList")
                    || std.mem.eql(u8, base, "HashMap")
                    || std.mem.eql(u8, base, "StringHashMap")
                    || std.mem.eql(u8, base, "AutoHashMap"))
                {
                    return true;
                }
                if (ta_id := cg.type_aliases.get(base)) {
                    cur = cg.pool.getTypeAlias(ta_id).target_ty;
                    continue;
                }
                return false;
            },
            else => return false,
        }
    }
    return false;
}

/// Returns true when `expr_id` is a non-owning shallow-copy container accessor call
/// (e.g. `ManagedVec.get(i)`, `ManagedStringMap.valueAt(slot)`, `Map.get(k)`), whose
/// returned RAII value is still owned by the container and must NOT be auto-dropped.
pub fn isNonOwningContainerAccessorExpr(cg: *Codegen, expr_id: ExprId): RaiiColError!bool {
    let cur = expr_id;
    let depth: usize = 0;
    while (cur != NO_NODE && depth < 12) : (depth += 1) {
        switch (cg.pool.getExpr(cur)) {
            .Question => |inner| { cur = inner; },
            .Unwrap => |inner| { cur = inner; },
            .QuestionFallback => |qf| { cur = qf.expr; },
            .NullCoalesce => |nc| { cur = nc.left; },
            .Catch => |cid| { cur = cg.pool.getCatchExpr(cid).expr; },
            .Call => |c| {
                if (c.callee == NO_NODE) return false;
                switch (cg.pool.getExpr(c.callee)) {
                    .Member => |mid| {
                        const mem = cg.pool.getMemberExpr(mid);
                        const prop = cg.astIdentText(mem.prop);
                        if (std.mem.eql(u8, prop, "valueAt")) return true;
                        const is_accessor = std.mem.eql(u8, prop, "get")
                            || std.mem.eql(u8, prop, "getOrNull")
                            || std.mem.eql(u8, prop, "peek")
                            || std.mem.eql(u8, prop, "front")
                            || std.mem.eql(u8, prop, "back")
                            || std.mem.eql(u8, prop, "first")
                            || std.mem.eql(u8, prop, "last");
                        if (!is_accessor) return false;
                        const obj_ty = inferCpType(cg, mem.obj)?;
                        return isKnownContainerTypeForAccessor(cg, obj_ty);
                    },
                    else => return false,
                }
            },
            else => return false,
        }
    }
    return false;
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
    if (!is_explicit_move && (is_field_or_elem_read || is_plain_ident_read || isNonOwningContainerAccessorExpr(cg, test_expr)?)) {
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

/// Marks a local variable's (or optional-capture alias's) drop flag as moved (`__x_moved = true;`).
pub fn emitMoveDropFlag(cg: *Codegen, src_sym: []const u8): RaiiColError!void {
    if (cg.is_state_machine) return;
    const owner = cg.resolveDropFlagVar(src_sym) orelse return;
    let line = OwnedBytes.init(cg.alloc);
    line.appendFmt("__{s}_moved = true;", .{owner})?;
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

// ============================================================================
// Output-Buffer Slice Heuristic & Intra-Module Return-Borrow Summary
// (1:1 parity with `cpc/src/codegen/borrow.rs::find_fn_returned_borrow_params`)
// ============================================================================

pub fn isComptimeOrTypeParam(cg: *Codegen, param_ty: TypeId, is_comptime: bool): bool {
    if (is_comptime) return true;
    if (param_ty == NO_NODE) return false;
    return switch (cg.pool.getType(param_ty)) {
        .Ref => |id| blk: {
            const nm = cg.astIdentText(id);
            break :blk std.mem.eql(u8, nm, "type") || std.mem.eql(u8, nm, "anytype");
        },
        else => false,
    };
}

fn unwrapRetOptOrErr(cg: *Codegen, tid: TypeId): TypeId {
    if (tid == NO_NODE) return NO_NODE;
    return switch (cg.pool.getType(tid)) {
        .Optional => |inner| inner,
        .ErrorUnion => |inner| inner,
        .ResultType => |r| r.ok_ty,
        else => tid,
    };
}

fn astSliceElemEquals(cg: *Codegen, a: TypeId, b: TypeId): bool {
    if (a == NO_NODE || b == NO_NODE) return false;
    if (a == b) return true;
    const ta = cg.pool.getType(a);
    const tb = cg.pool.getType(b);
    return switch (ta) {
        .U8 => tb == .U8,
        .I8 => tb == .I8,
        .U16 => tb == .U16,
        .I16 => tb == .I16,
        .U32 => tb == .U32,
        .I32 => tb == .I32,
        .U64 => tb == .U64,
        .I64 => tb == .I64,
        .I128 => tb == .I128,
        .U128 => tb == .U128,
        .ISize => tb == .ISize,
        .USize => tb == .USize,
        .F32 => tb == .F32,
        .F64 => tb == .F64,
        .Bool => tb == .Bool,
        .String => tb == .String,
        .Ref => |ida| switch (tb) {
            .Ref => |idb| std.mem.eql(u8, cg.astIdentText(ida), cg.astIdentText(idb)),
            else => false,
        },
        else => false,
    };
}

/// Returns true when a function returns a read-only slice (`[]const T` / `string`)
/// and accepts a mutable output buffer slice (`[]T` / `*[]T`) of the same element type.
pub fn hasMatchingMutOutSlice(cg: *Codegen, params_r: IdRange, ret_ty: TypeId): bool {
    const unwrapped = unwrapRetOptOrErr(cg, ret_ty);
    if (unwrapped == NO_NODE) return false;
    let ret_is_u8 = false;
    let ret_elem: TypeId = NO_NODE;
    switch (cg.pool.getType(unwrapped)) {
        .String => { ret_is_u8 = true; },
        .BorrowType => |bt| {
            if (!bt.is_mut && bt.inner != NO_NODE) {
                switch (cg.pool.getType(bt.inner)) {
                    .Array => |elem| { ret_elem = elem; },
                    else => return false,
                }
            } else {
                return false;
            }
        },
        else => return false,
    }
    const pids = cg.pool.getIdSlice(params_r);
    let i: usize = 0;
    while (i < pids.len) : (i += 1) {
        const pty = cg.pool.getParam(pids[i]).ty;
        if (pty == NO_NODE) continue;
        let cand_elem: TypeId = NO_NODE;
        switch (cg.pool.getType(pty)) {
            .Array => |elem| { cand_elem = elem; },
            .BorrowType => |bt| {
                if (bt.is_mut && bt.inner != NO_NODE) {
                    switch (cg.pool.getType(bt.inner)) {
                        .Array => |elem| { cand_elem = elem; },
                        else => {},
                    }
                }
            },
            else => {},
        }
        if (cand_elem != NO_NODE) {
            if (ret_is_u8) {
                if (cg.pool.getType(cand_elem) == .U8) return true;
            } else if (astSliceElemEquals(cg, cand_elem, ret_elem)) {
                return true;
            }
        }
    }
    return false;
}

pub fn isImmutSliceParam(cg: *Codegen, param_ty: TypeId): bool {
    if (param_ty == NO_NODE) return false;
    return switch (cg.pool.getType(param_ty)) {
        .String => true,
        .BorrowType => |bt| !bt.is_mut && bt.inner != NO_NODE && cg.pool.getType(bt.inner) == .Array,
        else => false,
    };
}

/// Exact intra-module return-borrow summary: returns a 64-bit mask of parameter indices
/// actually returned by `sig_fid`'s body, or `null` when bodyless / depth-limited / >64 params.
pub fn findFnReturnedBorrowMask(cg: *Codegen, sig_fid: FuncId): RaiiColError!(u64?) {
    let visited = ManagedStringMap<u8>.init(cg.alloc);
    return findFnReturnedBorrowMaskDepth(cg, sig_fid, 0, &visited);
}

fn findFnReturnedBorrowMaskDepth(
    cg: *Codegen,
    sig_fid: FuncId,
    depth: usize,
    visited: *ManagedStringMap<u8>,
): RaiiColError!(u64?) {
    if (sig_fid == NO_NODE || depth > 2) return null;
    const sig = cg.pool.getFunc(sig_fid);
    if (sig.body.body.len == 0) return null;
    const pids = cg.pool.getIdSlice(sig.params);
    if (pids.len > 64) return null;
    const fname = cg.astIdentText(sig.ident);
    if (visited.contains(fname)) return null;
    visited.put(fname, 1)?;

    let local_deps = ManagedStringMap<u64>.init(cg.alloc);
    let idx: usize = 0;
    while (idx < pids.len) : (idx += 1) {
        const p = cg.pool.getParam(pids[idx]);
        if (isComptimeOrTypeParam(cg, p.ty, p.is_comptime)
            || isAllocatorType(cg, p.ty)
            || isEnumOrScalarValueParam(cg, p.ty)
            || isFfiOpaqueOrRawPtrBorrow(cg, p.ty))
        {
            continue;
        }
        const bit: u64 = @as(u64, 1) << @as(u6, @intCast(idx));
        local_deps.put(cg.astIdentText(p.ident), bit)?;
    }

    let returned_mask: u64 = 0;
    analyzeFnBlockReturnDeps(cg, sig.body, sig_fid, &local_deps, &returned_mask, depth, 0, visited)?;
    * = visited.remove(fname);
    return returned_mask;
}

fn analyzeFnBlockReturnDeps(
    cg: *Codegen,
    block: BlockStmt,
    sig_fid: FuncId,
    local_deps: *ManagedStringMap<u64>,
    returned_mask: *u64,
    depth: usize,
    ast_depth: usize,
    visited: *ManagedStringMap<u8>,
): RaiiColError!void {
    if (ast_depth > 48) return;
    const sids = cg.pool.getIdSlice(block.body);
    let i: usize = 0;
    while (i < sids.len) : (i += 1) {
        analyzeFnStmtReturnDeps(cg, sids[i], sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited)?;
    }
}

fn analyzeFnStmtReturnDeps(
    cg: *Codegen,
    sid: StmtId,
    sig_fid: FuncId,
    local_deps: *ManagedStringMap<u64>,
    returned_mask: *u64,
    depth: usize,
    ast_depth: usize,
    visited: *ManagedStringMap<u8>,
): RaiiColError!void {
    if (sid == NO_NODE || ast_depth > 48) return;
    switch (cg.pool.getStmt(sid)) {
        .Var => |vid| {
            const v = cg.pool.getVarDecl(vid);
            const deps = if (v.init_expr != NO_NODE)
                analyzeFnExprParamDeps(cg, v.init_expr, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited)?
            else 0;
            if (v.pat != NO_NODE) {
                switch (cg.pool.getPattern(v.pat)) {
                    .Ident => |id| local_deps.put(cg.astIdentText(id), deps)?,
                    else => {},
                }
            }
        },
        .Return => |ret| {
            if (ret.arg != NO_NODE) {
                const deps = analyzeFnExprParamDeps(cg, ret.arg, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited)?;
                returned_mask.* |= deps;
            }
        },
        .Expr => |eid| {
            if (eid == NO_NODE) return;
            switch (cg.pool.getExpr(eid)) {
                .Bin => |bin| {
                    if (bin.op == BinaryOp.Assign) {
                        const rhs_deps = analyzeFnExprParamDeps(cg, bin.right, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited)?;
                        if (bin.left != NO_NODE) {
                            switch (cg.pool.getExpr(bin.left)) {
                                .Ident => |lid| {
                                    const nm = cg.astIdentText(lid);
                                    const prev = local_deps.get(nm) orelse 0;
                                    local_deps.put(nm, prev | rhs_deps)?;
                                },
                                else => {},
                            }
                        }
                        return;
                    }
                },
                else => {},
            }
            * = analyzeFnExprParamDeps(cg, eid, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited)?;
        },
        .If => |first_iid| {
            let cur_iid = first_iid;
            while (cur_iid != NO_NODE) {
                const cur_if = cg.pool.getIfStmt(cur_iid);
                const test_deps = analyzeFnExprParamDeps(cg, cur_if.cond, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited)?;
                if (cap := cur_if.capture) {
                    local_deps.put(cg.astIdentText(cap), test_deps)?;
                }
                analyzeFnStmtReturnDeps(cg, cur_if.cons, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited)?;
                if (cur_if.alt == NO_NODE) break;
                switch (cg.pool.getStmt(cur_if.alt)) {
                    .If => |next_iid| { cur_iid = next_iid; },
                    else => {
                        analyzeFnStmtReturnDeps(cg, cur_if.alt, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited)?;
                        break;
                    },
                }
            }
        },
        .While => |wid| {
            const w = cg.pool.getWhileStmt(wid);
            const test_deps = analyzeFnExprParamDeps(cg, w.cond, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited)?;
            if (cap := w.capture) {
                const nm = cg.astIdentText(cap);
                local_deps.put(nm, (local_deps.get(nm) orelse 0) | test_deps)?;
            }
            analyzeFnStmtReturnDeps(cg, w.body, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited)?;
            if (w.continue_expr != NO_NODE) {
                * = analyzeFnExprParamDeps(cg, w.continue_expr, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited)?;
            }
        },
        .For => |fid| {
            const f = cg.pool.getForStmt(fid);
            const iter_deps = analyzeFnExprParamDeps(cg, f.expr, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited)?;
            if (f.pat != NO_NODE) {
                switch (cg.pool.getPattern(f.pat)) {
                    .Ident => |id| {
                        const nm = cg.astIdentText(id);
                        local_deps.put(nm, (local_deps.get(nm) orelse 0) | iter_deps)?;
                    },
                    else => {},
                }
            }
            analyzeFnStmtReturnDeps(cg, f.body, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited)?;
        },
        .Match => |mid| {
            const m = cg.pool.getMatchExpr(mid);
            const disc_deps = analyzeFnExprParamDeps(cg, m.disc, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited)?;
            const aids = cg.pool.getIdSlice(m.arms);
            let i: usize = 0;
            while (i < aids.len) : (i += 1) {
                const arm = cg.pool.getMatchArm(aids[i]);
                if (cap := arm.capture) {
                    const nm = cg.astIdentText(cap);
                    local_deps.put(nm, (local_deps.get(nm) orelse 0) | disc_deps)?;
                }
                analyzeFnStmtReturnDeps(cg, arm.body, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited)?;
            }
        },
        .Block => |b| analyzeFnBlockReturnDeps(cg, b, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited)?,
        .UnsafeBlock => |b| analyzeFnBlockReturnDeps(cg, b, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited)?,
        .ComptimeBlock => |b| analyzeFnBlockReturnDeps(cg, b, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited)?,
        .ArenaBlock => |b| analyzeFnBlockReturnDeps(cg, b, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited)?,
        .TryCatch => |tcid| {
            const tc = cg.pool.getTryCatch(tcid);
            analyzeFnBlockReturnDeps(cg, tc.try_block, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited)?;
            if (tc.catch_body != NO_NODE) {
                analyzeFnStmtReturnDeps(cg, tc.catch_body, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited)?;
            }
        },
        else => {},
    }
}

fn analyzeFnExprParamDeps(
    cg: *Codegen,
    eid: ExprId,
    sig_fid: FuncId,
    local_deps: *ManagedStringMap<u64>,
    returned_mask: *u64,
    depth: usize,
    ast_depth: usize,
    visited: *ManagedStringMap<u8>,
): RaiiColError!u64 {
    if (eid == NO_NODE || ast_depth > 48) return 0;
    switch (cg.pool.getExpr(eid)) {
        .Lit => return 0,
        .Ident => |id| return local_deps.get(cg.astIdentText(id)) orelse 0,
        .Slice => |s| return analyzeFnExprParamDeps(cg, s.obj, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited),
        .Index => |idx| return analyzeFnExprParamDeps(cg, idx.obj, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited),
        .Member => |mid| return analyzeFnMemberDeps(cg, mid, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited),
        .OptMember => |mid| return analyzeFnMemberDeps(cg, mid, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited),
        .Borrow => |b| return analyzeFnExprParamDeps(cg, b.expr, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited),
        .Deref => |inner| return analyzeFnExprParamDeps(cg, inner, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited),
        .Question => |inner| return analyzeFnExprParamDeps(cg, inner, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited),
        .Unwrap => |inner| return analyzeFnExprParamDeps(cg, inner, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited),
        .Move => |inner| return analyzeFnExprParamDeps(cg, inner, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited),
        .Await => |inner| return analyzeFnExprParamDeps(cg, inner, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited),
        .ComptimeExpr => |inner| return analyzeFnExprParamDeps(cg, inner, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited),
        .ErrWrap => |inner| return analyzeFnExprParamDeps(cg, inner, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited),
        .Cast => |c| return analyzeFnExprParamDeps(cg, c.expr, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited),
        .Downcast => |did| return analyzeFnExprParamDeps(cg, cg.pool.getDowncastExpr(did).obj, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited),
        .QuestionFallback => |qf| {
            const a = analyzeFnExprParamDeps(cg, qf.expr, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited)?;
            const b = analyzeFnExprParamDeps(cg, qf.fallback, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited)?;
            return a | b;
        },
        .NullCoalesce => |nc| {
            const a = analyzeFnExprParamDeps(cg, nc.left, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited)?;
            const b = analyzeFnExprParamDeps(cg, nc.right, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited)?;
            return a | b;
        },
        .Catch => |cid| {
            const ce = cg.pool.getCatchExpr(cid);
            let out = analyzeFnExprParamDeps(cg, ce.expr, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited)?;
            if (ce.body != NO_NODE) {
                switch (cg.pool.getStmt(ce.body)) {
                    .Expr => |fb| {
                        out |= analyzeFnExprParamDeps(cg, fb, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited)?;
                    },
                    else => {
                        analyzeFnStmtReturnDeps(cg, ce.body, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited)?;
                    },
                }
            }
            return out;
        },
        .Return => |r| {
            if (r.value != NO_NODE) {
                const deps = analyzeFnExprParamDeps(cg, r.value, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited)?;
                returned_mask.* |= deps;
            }
            return 0;
        },
        .If => |iid| {
            const ie = cg.pool.getIfExpr(iid);
            const test_deps = analyzeFnExprParamDeps(cg, ie.cond, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited)?;
            if (cap := ie.capture) {
                local_deps.put(cg.astIdentText(cap), test_deps)?;
            }
            let out = analyzeFnExprParamDeps(cg, ie.cons, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited)?;
            if (ie.alt != NO_NODE) {
                out |= analyzeFnExprParamDeps(cg, ie.alt, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited)?;
            }
            return out;
        },
        .Unsafe => |b| return analyzeFnBlockExprDeps(cg, b, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited),
        .Comptime => |b| return analyzeFnBlockExprDeps(cg, b, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited),
        .Arena => |b| return analyzeFnBlockExprDeps(cg, b, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited),
        .LabeledBlock => |lbid| return analyzeFnBlockExprDeps(cg, cg.pool.getLabeledBlock(lbid).block, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited),
        .Match => |mid| {
            const m = cg.pool.getMatchExpr(mid);
            const disc_deps = analyzeFnExprParamDeps(cg, m.disc, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited)?;
            const aids = cg.pool.getIdSlice(m.arms);
            let out: u64 = 0;
            let i: usize = 0;
            while (i < aids.len) : (i += 1) {
                const arm = cg.pool.getMatchArm(aids[i]);
                if (cap := arm.capture) {
                    const nm = cg.astIdentText(cap);
                    local_deps.put(nm, (local_deps.get(nm) orelse 0) | disc_deps)?;
                }
                if (arm.body != NO_NODE) {
                    switch (cg.pool.getStmt(arm.body)) {
                        .Expr => |e| {
                            out |= analyzeFnExprParamDeps(cg, e, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited)?;
                        },
                        else => {
                            analyzeFnStmtReturnDeps(cg, arm.body, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited)?;
                        },
                    }
                }
            }
            return out;
        },
        .Call => |call| return analyzeFnCallDeps(cg, call.callee, call.args, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited),
        .OptCall => |call| return analyzeFnCallDeps(cg, call.callee, call.args, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited),
        .Array => |elems_r| {
            const elems = cg.pool.getIdSlice(elems_r);
            let out: u64 = 0;
            let i: usize = 0;
            while (i < elems.len) : (i += 1) {
                out |= analyzeFnExprParamDeps(cg, elems[i], sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited)?;
            }
            return out;
        },
        .Break => |br| return if (br.value != NO_NODE) analyzeFnExprParamDeps(cg, br.value, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited) else 0,
        .LabeledBreak => |lbid| {
            const lb = cg.pool.getLabeledBreak(lbid);
            return if (lb.value != NO_NODE) analyzeFnExprParamDeps(cg, lb.value, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited) else 0;
        },
        else => return 0,
    }
}

fn analyzeFnMemberDeps(
    cg: *Codegen,
    mid: u32,
    sig_fid: FuncId,
    local_deps: *ManagedStringMap<u64>,
    returned_mask: *u64,
    depth: usize,
    ast_depth: usize,
    visited: *ManagedStringMap<u8>,
): RaiiColError!u64 {
    const mem = cg.pool.getMemberExpr(mid);
    if (mem.obj != NO_NODE) {
        switch (cg.pool.getExpr(mem.obj)) {
            .Ident => |oid| {
                const oname = cg.astIdentText(oid);
                const sig = cg.pool.getFunc(sig_fid);
                const pids = cg.pool.getIdSlice(sig.params);
                let i: usize = 0;
                while (i < pids.len) : (i += 1) {
                    const p = cg.pool.getParam(pids[i]);
                    if (std.mem.eql(u8, cg.astIdentText(p.ident), oname)) {
                        if (isStructSliceOrPtrField(cg, p.ty, cg.astIdentText(mem.prop))) return 0;
                        break;
                    }
                }
            },
            else => {},
        }
    }
    return analyzeFnExprParamDeps(cg, mem.obj, sig_fid, local_deps, returned_mask, depth, ast_depth, visited);
}

fn analyzeFnCallDeps(
    cg: *Codegen,
    callee: ExprId,
    args_r: IdRange,
    sig_fid: FuncId,
    local_deps: *ManagedStringMap<u64>,
    returned_mask: *u64,
    depth: usize,
    ast_depth: usize,
    visited: *ManagedStringMap<u8>,
): RaiiColError!u64 {
    if (callee == NO_NODE) return 0;
    const aids = cg.pool.getIdSlice(args_r);
    switch (cg.pool.getExpr(callee)) {
        .Member => |mid| {
            const mem = cg.pool.getMemberExpr(mid);
            if (isAllocatingMemberCall(cg, mem)) return 0;
            let out = analyzeFnExprParamDeps(cg, mem.obj, sig_fid, local_deps, returned_mask, depth, ast_depth, visited)?;
            let i: usize = 0;
            while (i < aids.len) : (i += 1) {
                out |= analyzeFnExprParamDeps(cg, aids[i], sig_fid, local_deps, returned_mask, depth, ast_depth, visited)?;
            }
            return out;
        },
        .Ident => |fid| {
            const sym = cg.astIdentText(fid);
            if (std.mem.eql(u8, sym, "@as")) {
                return if (aids.len > 1) analyzeFnExprParamDeps(cg, aids[1], sig_fid, local_deps, returned_mask, depth, ast_depth, visited) else 0;
            }
            if (std.mem.eql(u8, sym, "@ptrCast") || std.mem.eql(u8, sym, "@alignCast") || std.mem.eql(u8, sym, "@fieldParentPtr")) {
                return if (aids.len > 0) analyzeFnExprParamDeps(cg, aids[aids.len - 1], sig_fid, local_deps, returned_mask, depth, ast_depth, visited) else 0;
            }
            const cur_sig = cg.pool.getFunc(sig_fid);
            if (std.mem.eql(u8, sym, cg.astIdentText(cur_sig.ident)) || visited.contains(sym)) {
                return 0;
            }
            if (callee_fid := cg.fn_sigs.get(sym)) {
                if (ret_mask := findFnReturnedBorrowMaskDepth(cg, callee_fid, depth + 1, visited)?) {
                    let out: u64 = 0;
                    let pi: usize = 0;
                    while (pi < aids.len && pi < 64) : (pi += 1) {
                        const bit: u64 = @as(u64, 1) << @as(u6, @intCast(pi));
                        if ((ret_mask & bit) != 0) {
                            out |= analyzeFnExprParamDeps(cg, aids[pi], sig_fid, local_deps, returned_mask, depth, ast_depth, visited)?;
                        }
                    }
                    return out;
                }
                const callee_sig = cg.pool.getFunc(callee_fid);
                const cpids = cg.pool.getIdSlice(callee_sig.params);
                let ci: usize = 0;
                while (ci < cpids.len) : (ci += 1) {
                    if (isAllocatorType(cg, cg.pool.getParam(cpids[ci]).ty)) return 0;
                }
                if (callee_sig.return_type != NO_NODE && hasMatchingMutOutSlice(cg, callee_sig.params, callee_sig.return_type)) {
                    let out: u64 = 0;
                    let pi: usize = 0;
                    while (pi < cpids.len && pi < aids.len) : (pi += 1) {
                        const p = cg.pool.getParam(cpids[pi]);
                        if (isComptimeOrTypeParam(cg, p.ty, p.is_comptime) || isImmutSliceParam(cg, p.ty)) continue;
                        out |= analyzeFnExprParamDeps(cg, aids[pi], sig_fid, local_deps, returned_mask, depth, ast_depth, visited)?;
                    }
                    return out;
                }
            }
        },
        else => {},
    }
    let out: u64 = 0;
    let i: usize = 0;
    while (i < aids.len) : (i += 1) {
        out |= analyzeFnExprParamDeps(cg, aids[i], sig_fid, local_deps, returned_mask, depth, ast_depth, visited)?;
    }
    return out;
}

fn analyzeFnBlockExprDeps(
    cg: *Codegen,
    block: BlockStmt,
    sig_fid: FuncId,
    local_deps: *ManagedStringMap<u64>,
    returned_mask: *u64,
    depth: usize,
    ast_depth: usize,
    visited: *ManagedStringMap<u8>,
): RaiiColError!u64 {
    if (ast_depth > 48) return 0;
    const sids = cg.pool.getIdSlice(block.body);
    let out: u64 = 0;
    let i: usize = 0;
    while (i < sids.len) : (i += 1) {
        const is_last = i + 1 == sids.len;
        if (sids[i] == NO_NODE) continue;
        switch (cg.pool.getStmt(sids[i])) {
            .Expr => |eid| {
                if (is_last) {
                    out |= analyzeFnExprParamDeps(cg, eid, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited)?;
                    continue;
                }
                if (eid != NO_NODE) {
                    switch (cg.pool.getExpr(eid)) {
                        .Break => |br| {
                            if (br.value != NO_NODE) {
                                out |= analyzeFnExprParamDeps(cg, br.value, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited)?;
                                continue;
                            }
                        },
                        .LabeledBreak => |lbid| {
                            const lb = cg.pool.getLabeledBreak(lbid);
                            if (lb.value != NO_NODE) {
                                out |= analyzeFnExprParamDeps(cg, lb.value, sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited)?;
                                continue;
                            }
                        },
                        else => {},
                    }
                }
                analyzeFnStmtReturnDeps(cg, sids[i], sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited)?;
            },
            else => {
                analyzeFnStmtReturnDeps(cg, sids[i], sig_fid, local_deps, returned_mask, depth, ast_depth + 1, visited)?;
            },
        }
    }
    return out;
}
