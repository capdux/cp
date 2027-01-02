// cpc_cp/src/codegen/expr/call_spawn.cp
// Split companion of `expr/call.cp` (keeps both files <= 1,450 LOC).
// Handles `spawn` / `spawn.cpu({ stack_size })` + `CpTaskHandle`/`CpTask`,
// closure capture emission, sync/JSON/Math/reflect/Managed member builtins,
// special free calls (`drop`, `test`, `expect_eq`, `serve`, `json`, `next`),
// expected tuple/fixed-array/field lowering, and void-value Zig map detection.

import std from "std";
import {
    OwnedBytes, ManagedVec, ManagedStringMap, RaiiColError,
} from "cap:col";
import { Span, NO_NODE } from "../../span.cp";
import {
    IdRange, TypeId, TypeNode, ArraySize, FixedArrayType,
    ExprId, Expr, Lit, StmtId, ArrowExprId, ArrowBody,
    MemberExpr, CallExpr, BorrowTypeNode,
} from "../../ast.cp";
import {
    findReferencedVarsInExpr, findReferencedVarsInBlock, getDeclaredVarsInBlock,
} from "../../ast_visitor.cp";
import { Codegen } from "../state.cp";
import {
    mapTypeName, mapTypeToZig, mapTypeToOwned, fixedOrVecElemType,
    typeFromNameStatic, isBuiltinRaiiType, isRefcountedType,
    buildDropCallSnippet,
} from "../types_map.cp";
import { inferCpType } from "../types_infer.cp";
import { inferZigExprType } from "../types_infer_zig.cp";
import { emitStmt } from "../stmt.cp";
import { emitHttpServe } from "./builtin.cp";
import { emitExprToOwned } from "./mod.cp";

fn isAsciiUpper(b: u8): bool {
    return b >= 'A' && b <= 'Z';
}

pub fn blockReturnsValue(cg: *Codegen, body: IdRange): bool {
    const sids = cg.pool.getIdSlice(body);
    if (sids.len == 0) return false;
    switch (cg.pool.getStmt(sids[sids.len - 1])) {
        .Return => return true,
        .If => |if_id| {
            const ifs = cg.pool.getIfStmt(if_id);
            if (ifs.alt == NO_NODE) return false;
            return stmtReturnsValue(cg, ifs.cons) && stmtReturnsValue(cg, ifs.alt);
        },
        .Block => |b| return blockReturnsValue(cg, b.body),
        else => return false,
    }
}

fn stmtReturnsValue(cg: *Codegen, sid: StmtId): bool {
    if (sid == NO_NODE) return false;
    switch (cg.pool.getStmt(sid)) {
        .Return => return true,
        .Block => |b| return blockReturnsValue(cg, b.body),
        .If => |if_id| {
            const ifs = cg.pool.getIfStmt(if_id);
            if (ifs.alt == NO_NODE) return false;
            return stmtReturnsValue(cg, ifs.cons) && stmtReturnsValue(cg, ifs.alt);
        },
        else => return false,
    }
}

/// Computes captured local variables for an `ArrowExpr` and emits `sub_ctx.<v> = <src>; `.
pub fn emitArrowCaptures(
    cg: *Codegen,
    arrow_id: ArrowExprId,
    out: *OwnedBytes,
    boundary_label: []const u8,
): RaiiColError!void {
    const arrow = cg.pool.getArrowExpr(arrow_id);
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
                if (decls.isOccupied(di)) {
                    * = refs.remove(decls.keyAt(di));
                }
            }
        },
    }
    const pids = cg.pool.getIdSlice(arrow.params);
    let pi: usize = 0;
    while (pi < pids.len) : (pi += 1) {
        switch (cg.pool.getPattern(pids[pi])) {
            .Ident => |pid| {
                * = refs.remove(cg.astIdentText(pid));
            },
            else => {},
        }
    }

    let ri: usize = 0;
    while (ri < refs.slotCount()) : (ri += 1) {
        if (!refs.isOccupied(ri)) continue;
        const r = refs.keyAt(ri);
        if (std.mem.eql(u8, r, "this") || std.mem.eql(u8, r, "_")) {
            if (cg.locals.contains("self") || !cg.current_class_name.isEmpty()) {
                if (cg.is_state_machine) {
                    out.appendSlice("sub_ctx.self = ctx.self; ")?;
                } else {
                    out.appendSlice("sub_ctx.self = self; ")?;
                }
            }
            continue;
        }
        if (!cg.locals.contains(r)) continue;
        if (cg.var_is_ref_struct.contains(r)) {
            let msg = OwnedBytes.init(cg.alloc);
            msg.appendFmt(
                "Stack-bound ref struct '{s}' cannot be captured across {s} boundary",
                .{ r, boundary_label },
            )?;
            cg.reportErrorAt(arrow.span, msg.asSlice())?;
        }
        if (cg.moved_vars.contains(r)) {
            let msg = OwnedBytes.init(cg.alloc);
            msg.appendFmt("Use of moved variable '{s}'", .{r})?;
            cg.reportErrorAt(arrow.span, msg.asSlice())?;
        }
        if (cg.is_state_machine) {
            out.appendFmt("sub_ctx.{s} = ctx.{s}; ", .{ r, r })?;
        } else {
            out.appendFmt("sub_ctx.{s} = {s}; ", .{ r, r })?;
        }
    }
}

/// Emits `spawn(...)`, `@task_spawn(...)`, `spawn.cpu(...)`, and `@task_spawn_cpu(...)`.
pub fn emitSpawnCall(
    cg: *Codegen,
    callee: []const u8,
    aids: []const u32,
    out: *OwnedBytes,
): RaiiColError!bool {
    const is_spawn = (std.mem.eql(u8, callee, "spawn") || std.mem.eql(u8, callee, "@task_spawn")) && aids.len == 1;
    const is_cpu = std.mem.eql(u8, callee, "@task_spawn_cpu") && (aids.len == 1 || aids.len == 2);
    if (!is_spawn && !is_cpu) return false;

    let stack_size_buf = OwnedBytes.fromSlice(cg.alloc, "0")?;
    let fn_arg: u32 = aids[0];
    if (is_cpu && aids.len == 2) {
        fn_arg = aids[1];
        switch (cg.pool.getExpr(aids[0])) {
            .Object => |fields| {
                const fids = cg.pool.getIdSlice(fields);
                let i: usize = 0;
                while (i < fids.len) : (i += 1) {
                    const f = cg.pool.getObjectField(fids[i]);
                    if (k := f.key) {
                        const ks = cg.astIdentText(k);
                        if (std.mem.eql(u8, ks, "stack_size") || std.mem.eql(u8, ks, "stackSize")) {
                            stack_size_buf.clear();
                            let sv = emitExprToOwned(cg, f.val)?;
                            stack_size_buf.appendSlice(sv.asSlice())?;
                            break;
                        }
                    }
                }
            },
            else => {
                stack_size_buf.clear();
                let sv = emitExprToOwned(cg, aids[0])?;
                stack_size_buf.appendSlice(sv.asSlice())?;
            },
        }
    }

    let task_fn_buf = OwnedBytes.init(cg.alloc);
    let captures = OwnedBytes.init(cg.alloc);
    switch (cg.pool.getExpr(fn_arg)) {
        .Ident => |id| {
            task_fn_buf.appendSlice(cg.astIdentText(id))?;
        },
        .Arrow => |aid| {
            emitArrowCaptures(cg, aid, &captures, "parallel task spawn")?;
            let l_name = emitExprToOwned(cg, fn_arg)?;
            task_fn_buf.appendSlice(l_name.asSlice())?;
        },
        else => {
            task_fn_buf.appendSlice("Unknown")?;
        },
    }

    let rt_act = cg.rtSym("global_active_tasks")?;
    let rt_nid = cg.rtSym("current_node_id")?;
    let rt_lid = cg.rtSym("next_local_id")?;
    const task_fn = task_fn_buf.asSlice();

    if (is_cpu) {
        out.appendFmt(
            "(blk: {{ _ = {s}.fetchAdd(1, .acquire); const arena_ptr = std.heap.page_allocator.create(std.heap.ArenaAllocator) catch unreachable; arena_ptr.* = std.heap.ArenaAllocator.init(std.heap.page_allocator); const task_ptr = arena_ptr.allocator().create(CpTask) catch unreachable; task_ptr.* = .{{ .arena = arena_ptr }}; const sub_ctx = arena_ptr.allocator().create({s}_Context) catch unreachable; sub_ctx.* = undefined; sub_ctx.pc = 0; sub_ctx.arena = arena_ptr; sub_ctx._parent = @ptrCast(task_ptr); sub_ctx._parent_fn = @ptrCast(&__cp_task_bridge); {s} const p = PID{{ .node_id = {s}, .local_id = {s} }}; {s} += 1; sub_ctx._self = p; const _CpuRunner = struct {{ pub fn run(c: *anyopaque) void {{ {s}(c) catch {{}}; }} }}; const _stack_bytes: usize = cp_resolve_cpu_stack_size(@as(usize, @intCast({s}))); const _cfg: std.Thread.SpawnConfig = if (_stack_bytes > 0) .{{ .stack_size = _stack_bytes }} else .{{}}; const _th = std.Thread.spawn(_cfg, _CpuRunner.run, .{{@as(*anyopaque, @ptrCast(sub_ctx))}}) catch unreachable; task_ptr.lock.acquire(); task_ptr.os_thread = _th; task_ptr.lock.release(); break :blk task_ptr; }})",
            .{
                rt_act.asSlice(), task_fn, captures.asSlice(),
                rt_nid.asSlice(), rt_lid.asSlice(), rt_lid.asSlice(),
                task_fn, stack_size_buf.asSlice(),
            },
        )?;
        return true;
    }

    out.appendFmt(
        "(blk: {{ _ = {s}.fetchAdd(1, .acquire); const arena_ptr = std.heap.page_allocator.create(std.heap.ArenaAllocator) catch unreachable; arena_ptr.* = std.heap.ArenaAllocator.init(std.heap.page_allocator); const task_ptr = arena_ptr.allocator().create(CpTask) catch unreachable; task_ptr.* = .{{ .arena = arena_ptr }}; const sub_ctx = arena_ptr.allocator().create({s}_Context) catch unreachable; sub_ctx.* = undefined; sub_ctx.pc = 0; sub_ctx.arena = arena_ptr; sub_ctx._parent = @ptrCast(task_ptr); sub_ctx._parent_fn = @ptrCast(&__cp_task_bridge); {s} const p = PID{{ .node_id = {s}, .local_id = {s} }}; {s} += 1; sub_ctx._self = p; schedule(@ptrCast(&{s}), @ptrCast(sub_ctx)); break :blk task_ptr; }})",
        .{
            rt_act.asSlice(), task_fn, captures.asSlice(),
            rt_nid.asSlice(), rt_lid.asSlice(), rt_lid.asSlice(),
            task_fn,
        },
    )?;
    return true;
}

/// Emits special free calls (`Shared`, `Mutex`, `RwLock`, `Atomic`, `drop`, `Error`,
/// `test`, `expect_eq`, `serve`, `json`, `next`).
pub fn emitSpecialFreeCall(
    cg: *Codegen,
    callee: []const u8,
    aids: []const u32,
    out: *OwnedBytes,
): RaiiColError!bool {
    if (!cg.has_imported_ptr && std.mem.eql(u8, callee, "Shared") && aids.len > 0) {
        let arg = emitExprToOwned(cg, aids[0])?;
        out.appendFmt(
            "(blk: {{ const _val = {s}; const _T = @TypeOf(_val); if (comptime @typeInfo(_T) == .pointer) break :blk _val else {{ const _p = std.heap.page_allocator.create(_T) catch unreachable; _p.* = _val; break :blk _p; }} }})",
            .{arg.asSlice()},
        )?;
        return true;
    }
    if (std.mem.eql(u8, callee, "Mutex")) {
        if (aids.len == 0) {
            out.appendSlice("CpBareMutex{}")?;
        } else {
            let arg = emitExprToOwned(cg, aids[0])?;
            out.appendFmt("cp_make_mutex({s})", .{arg.asSlice()})?;
        }
        return true;
    }
    if (std.mem.eql(u8, callee, "RwLock")) {
        if (aids.len == 0) {
            out.appendSlice("CpBareRwLock{}")?;
        } else {
            let arg = emitExprToOwned(cg, aids[0])?;
            out.appendFmt("cp_make_rwlock({s})", .{arg.asSlice()})?;
        }
        return true;
    }
    if (std.mem.eql(u8, callee, "Atomic")) {
        if (aids.len == 0) {
            out.appendSlice("cp_make_atomic(@as(i32, 0))")?;
        } else {
            let arg = emitExprToOwned(cg, aids[0])?;
            out.appendFmt("cp_make_atomic({s})", .{arg.asSlice()})?;
        }
        return true;
    }
    if (std.mem.eql(u8, callee, "drop") && aids.len == 1 && !cg.fn_sigs.contains("drop")) {
        let inner_arg = aids[0];
        switch (cg.pool.getExpr(inner_arg)) {
            .Move => |m| { inner_arg = m; },
            else => {},
        }
        switch (cg.pool.getExpr(inner_arg)) {
            .Ident => |id| {
                const sym_buf = OwnedBytes.fromSlice(cg.alloc, cg.astIdentText(id))?;
                const sym = sym_buf.asSlice();
                if (cg.current_fn_params.contains(sym) && !cg.move_fn_params.contains(sym)) {
                    let msg = OwnedBytes.init(cg.alloc);
                    msg.appendFmt("Cannot drop borrowed reference or read-only parameter '{s}'", .{sym})?;
                    cg.reportErrorAt(id.span, msg.asSlice())?;
                }
                let gen = emitExprToOwned(cg, inner_arg)?;
                cg.markMoved(sym)?;
                let drop_body = buildDropCallSnippet(cg.alloc, gen.asSlice())?;
                if (!cg.is_state_machine) {
                    if (owner := cg.resolveDropFlagVar(sym)) {
                        out.appendFmt(
                            "(blk: {{ if (!__{s}_moved) {{ __{s}_moved = true; {s} }} break :blk {{}}; }})",
                            .{ owner, owner, drop_body.asSlice() },
                        )?;
                        return true;
                    }
                }
                out.appendFmt("(blk: {{ {s} break :blk {{}}; }})", .{drop_body.asSlice()})?;
            },
            else => {
                let gen = emitExprToOwned(cg, inner_arg)?;
                let drop_body = buildDropCallSnippet(cg.alloc, "__cp_drop_tmp")?;
                out.appendFmt(
                    "(blk: {{ var __cp_drop_tmp = {s}; _ = &__cp_drop_tmp; {s} break :blk {{}}; }})",
                    .{ gen.asSlice(), drop_body.asSlice() },
                )?;
            },
        }
        return true;
    }
    if (std.mem.eql(u8, callee, "Error")) {
        let code = if (aids.len > 0) emitExprToOwned(cg, aids[0])? else OwnedBytes.fromSlice(cg.alloc, "0")?;
        let msg = if (aids.len > 1) emitExprToOwned(cg, aids[1])? else OwnedBytes.fromSlice(cg.alloc, "\"\"")?;
        out.appendFmt("Error.init({s}, {s})", .{ code.asSlice(), msg.asSlice() })?;
        return true;
    }
    if (std.mem.eql(u8, callee, "test") && (aids.len == 2 || aids.len == 3)) {
        let name = emitExprToOwned(cg, aids[0])?;
        let lambda_arg: u32 = aids[1];
        if (aids.len == 3) {
            const a1_arrow = switch (cg.pool.getExpr(aids[1])) { .Arrow => true, else => false };
            const a2_fn = switch (cg.pool.getExpr(aids[2])) { .Arrow, .Ident => true, else => false };
            if (!a1_arrow && a2_fn) lambda_arg = aids[2];
        }
        const resolved_lambda_arg: u32 = lambda_arg;
        let is_sync_named_fn = false;
        switch (cg.pool.getExpr(resolved_lambda_arg)) {
            .Ident => |id| {
                const sym = cg.astIdentText(id);
                if (!std.mem.eql(u8, sym, "main")) {
                    if (fid := cg.fn_sigs.get(sym)) {
                        is_sync_named_fn = !cg.pool.getFunc(fid).is_async;
                    }
                }
            },
            else => {},
        }
        let effective_lambda_arg: u32 = resolved_lambda_arg;
        switch (cg.pool.getExpr(resolved_lambda_arg)) {
            .Arrow => |aid| {
                let arr = cg.pool.getArrowExpr(aid);
                if (arr.return_type == NO_NODE) {
                    const void_ty = cg.pool.pushType(TypeNode.Void)?;
                    arr.return_type = cg.pool.pushType(TypeNode{ ErrorUnion: void_ty })?;
                    const new_aid = cg.pool.pushArrowExpr(arr)?;
                    effective_lambda_arg = cg.pool.pushExpr(Expr{ Arrow: new_aid })?;
                }
            },
            else => {},
        }
        let lambda = emitExprToOwned(cg, effective_lambda_arg)?;
        let rt_tot = cg.rtSym("__cap_test_total")?;
        let rt_pas = cg.rtSym("__cap_test_passed")?;
        let rt_fai = cg.rtSym("__cap_test_failed")?;
        if (is_sync_named_fn) {
            out.appendFmt(
                "(blk: {{ {s} += 1; const __start_fails = {s}; @import(\"std\").debug.print(\"\\n▶ RUN   {{s}}\\n\", .{{{s}}}); const __test_res = {s}(); if (comptime @typeInfo(@TypeOf(__test_res)) == .error_union) {{ if (__test_res) |_| {{}} else |e| {{ if (@as(anyerror, e) != error.TestFailed) {{ @import(\"std\").debug.print(\"❌ Panic: {{any}}\\n\", .{{e}}); {s} += 1; }} }} }} if ({s} == __start_fails) {{ @import(\"std\").debug.print(\"✔ PASS  {{s}}\\n\", .{{{s}}}); {s} += 1; }} else {{ @import(\"std\").debug.print(\"❌ FAIL  {{s}}\\n\", .{{{s}}}); }} break :blk {{}}; }})",
                .{
                    rt_tot.asSlice(), rt_fai.asSlice(), name.asSlice(), lambda.asSlice(),
                    rt_fai.asSlice(), rt_fai.asSlice(), name.asSlice(), rt_pas.asSlice(), name.asSlice(),
                },
            )?;
            return true;
        }
        let rt_nid = cg.rtSym("current_node_id")?;
        let rt_lid = cg.rtSym("next_local_id")?;
        out.appendFmt(
            "(blk: {{ {s} += 1; const __start_fails = {s}; @import(\"std\").debug.print(\"\\n▶ RUN   {{s}}\\n\", .{{{s}}}); var _test_arena = std.heap.ArenaAllocator.init(std.heap.page_allocator); defer _test_arena.deinit(); var test_ctx: {s}_Context = undefined; test_ctx.pc = 0; test_ctx._self = PID{{ .node_id = {s}, .local_id = {s} }}; {s} += 1; test_ctx._parent = null; test_ctx._parent_fn = null; test_ctx.arena = &_test_arena; test_ctx.received_msg = null; test_ctx.received_sender = null; test_ctx.await_result = null; {s}(&test_ctx) catch |e| {{ if (e != error.TestFailed) {{ @import(\"std\").debug.print(\"❌ Panic: {{any}}\\n\", .{{e}}); {s} += 1; }} }}; if ({s} == __start_fails) {{ @import(\"std\").debug.print(\"✔ PASS  {{s}}\\n\", .{{{s}}}); {s} += 1; }} else {{ @import(\"std\").debug.print(\"❌ FAIL  {{s}}\\n\", .{{{s}}}); }} break :blk {{}}; }})",
            .{
                rt_tot.asSlice(), rt_fai.asSlice(), name.asSlice(), lambda.asSlice(),
                rt_nid.asSlice(), rt_lid.asSlice(), rt_lid.asSlice(),
                lambda.asSlice(), rt_fai.asSlice(), rt_fai.asSlice(), name.asSlice(),
                rt_pas.asSlice(), name.asSlice(),
            },
        )?;
        return true;
    }
    if (std.mem.eql(u8, callee, "expect_eq") && aids.len == 2) {
        let a = emitExprToOwned(cg, aids[0])?;
        let b = emitExprToOwned(cg, aids[1])?;
        let rt_fai = cg.rtSym("__cap_test_failed")?;
        const lbl_id = cg.nextTmp();
        out.appendFmt(
            "(blk_{d}: {{ const _a = {s}; const _b = {s}; const is_eq = cp_eq(_a, _b); if (!is_eq) {{ @import(\"std\").debug.print(\"\\n    ❌ Assertion Failed!\\n    Expected: {{any}}\\n    Got:      {{any}}\\n\", .{{ _b, _a }}); {s} += 1; return error.TestFailed; }} break :blk_{d} {{}}; }})",
            .{ lbl_id, a.asSlice(), b.asSlice(), rt_fai.asSlice(), lbl_id },
        )?;
        return true;
    }
    if (std.mem.eql(u8, callee, "serve") && aids.len > 0) {
        emitHttpServe(cg, aids[0], out)?;
        return true;
    }
    if (std.mem.eql(u8, callee, "json") && aids.len == 1) {
        let arg = emitExprToOwned(cg, aids[0])?;
        out.appendFmt(
            "(blk: {{\n    const _val = {s};\n    const _fmt = if (@typeInfo(@TypeOf(_val)) == .pointer) _val.* else _val;\n    const _raw_json = @import(\"std\").fmt.allocPrint(std.heap.page_allocator, \"{{f}}\", .{{@import(\"std\").json.fmt(_fmt, .{{}})}}) catch unreachable;\n    const _res = Response._create(std.heap.page_allocator) catch unreachable;\n    _res.init(_raw_json);\n    _res.contentType = \"application/json\";\n    break :blk _res;\n}})",
            .{arg.asSlice()},
        )?;
        return true;
    }
    if (std.mem.eql(u8, callee, "next") && !cg.current_next_callee.isEmpty()) {
        let args_str = OwnedBytes.init(cg.alloc);
        let i: usize = 0;
        while (i < aids.len) : (i += 1) {
            if (i > 0) args_str.appendSlice(", ")?;
            let a = emitExprToOwned(cg, aids[i])?;
            args_str.appendSlice(a.asSlice())?;
        }
        const next_fn = cg.strSlice(cg.current_next_callee);
        if (cg.is_class_method) {
            out.appendFmt("self.{s}({s})", .{ next_fn, args_str.asSlice() })?;
        } else if (!cg.current_class_name.isEmpty()) {
            out.appendFmt("{s}.{s}({s})", .{ cg.strSlice(cg.current_class_name), next_fn, args_str.asSlice() })?;
        } else {
            out.appendFmt("{s}({s})", .{ next_fn, args_str.asSlice() })?;
        }
        return true;
    }
    return false;
}

/// Emits special member calls on `reflect`, `string`/`String`, `JSON`, `Enum.get/has`,
/// `Managed`, `Shared.new`, `Mutex`/`RwLock`/`Atomic`, sync guards, and `Math.*`.
pub fn emitMemberSpecialCall(
    cg: *Codegen,
    mem: MemberExpr,
    prop: []const u8,
    aids: []const u32,
    raw_obj_ty: TypeId,
    out: *OwnedBytes,
): RaiiColError!bool {
    if (mem.obj != NO_NODE) {
        switch (cg.pool.getExpr(mem.obj)) {
            .Ident => |id| {
                const sym_buf = OwnedBytes.fromSlice(cg.alloc, cg.astIdentText(id))?;
                const sym = sym_buf.asSlice();
                if (std.mem.eql(u8, sym, "reflect") && aids.len == 2) {
                    let target = emitExprToOwned(cg, aids[0])?;
                    let name = emitExprToOwned(cg, aids[1])?;
                    if (std.mem.eql(u8, prop, "hasMethod")) {
                        out.appendFmt("@hasDecl({s}, {s})", .{ target.asSlice(), name.asSlice() })?;
                        return true;
                    }
                    if (std.mem.eql(u8, prop, "hasField")) {
                        out.appendFmt("@hasField({s}, {s})", .{ target.asSlice(), name.asSlice() })?;
                        return true;
                    }
                    if (std.mem.eql(u8, prop, "has")) {
                        out.appendFmt(
                            "(@hasDecl({s}, {s}) or @hasField({s}, {s}))",
                            .{ target.asSlice(), name.asSlice(), target.asSlice(), name.asSlice() },
                        )?;
                        return true;
                    }
                }
                if ((std.mem.eql(u8, sym, "string") || std.mem.eql(u8, sym, "String"))
                    && std.mem.eql(u8, prop, "from")
                    && aids.len == 1)
                {
                    let arg = emitExprToOwned(cg, aids[0])?;
                    out.appendFmt("cp_string_from({s})", .{arg.asSlice()})?;
                    return true;
                }
                if (std.mem.eql(u8, sym, "JSON") && aids.len > 0) {
                    if (std.mem.eql(u8, prop, "stringify") || std.mem.eql(u8, prop, "encode")) {
                        let arg = emitExprToOwned(cg, aids[0])?;
                        out.appendFmt(
                            "(blk: {{ const __jv = {s}; break :blk std.fmt.allocPrint(std.heap.smp_allocator, \"{{f}}\", .{{std.json.fmt(if (@typeInfo(@TypeOf(__jv)) == .pointer and @typeInfo(@TypeOf(__jv)).pointer.size == .one) __jv.* else __jv, .{{}})}}) catch unreachable; }})",
                            .{arg.asSlice()},
                        )?;
                        return true;
                    }
                    if (std.mem.eql(u8, prop, "parse") || std.mem.eql(u8, prop, "decode")) {
                        let is_type_arg = false;
                        let zig_ty = OwnedBytes.init(cg.alloc);
                        switch (cg.pool.getExpr(aids[0])) {
                            .TypeVal => |tv| {
                                is_type_arg = true;
                                mapTypeToZig(cg, tv.target_ty, &zig_ty)?;
                            },
                            .Ident => |tid| {
                                const tsym = cg.astIdentText(tid);
                                const is_t = isJsonPrimType(tsym)
                                    || cg.class_defs.contains(tsym)
                                    || cg.enum_defs.contains(tsym)
                                    || cg.trait_defs.contains(tsym)
                                    || (!cg.locals.contains(tsym)
                                        && !cg.globals.contains(tsym)
                                        && tsym.len > 0 && isAsciiUpper(tsym[0]));
                                if (is_t) {
                                    is_type_arg = true;
                                    mapTypeName(cg, tsym, &zig_ty)?;
                                }
                            },
                            else => {},
                        }
                        if (is_type_arg) {
                            if (aids.len >= 3) {
                                let alloc_arg = emitExprToOwned(cg, aids[1])?;
                                let str_arg = emitExprToOwned(cg, aids[2])?;
                                out.appendFmt(
                                    "std.json.parseFromSliceLeaky({s}, {s}, {s}, .{{ .ignore_unknown_fields = true, .allocate = .alloc_if_needed }})",
                                    .{ zig_ty.asSlice(), alloc_arg.asSlice(), str_arg.asSlice() },
                                )?;
                            } else if (aids.len >= 2) {
                                let str_arg = emitExprToOwned(cg, aids[1])?;
                                out.appendFmt(
                                    "std.json.parseFromSliceLeaky({s}, std.heap.smp_allocator, {s}, .{{ .ignore_unknown_fields = true, .allocate = .alloc_if_needed }})",
                                    .{ zig_ty.asSlice(), str_arg.asSlice() },
                                )?;
                            } else {
                                out.appendFmt(
                                    "std.json.parseFromSliceLeaky({s}, std.heap.smp_allocator, \"\", .{{ .ignore_unknown_fields = true, .allocate = .alloc_if_needed }})",
                                    .{zig_ty.asSlice()},
                                )?;
                            }
                        } else if (aids.len >= 2) {
                            let alloc_arg = emitExprToOwned(cg, aids[0])?;
                            let str_arg = emitExprToOwned(cg, aids[1])?;
                            out.appendFmt("JSON.parse({s}, {s})", .{ alloc_arg.asSlice(), str_arg.asSlice() })?;
                        } else {
                            let str_arg = emitExprToOwned(cg, aids[0])?;
                            out.appendFmt("JSON.parse(std.heap.smp_allocator, {s})", .{str_arg.asSlice()})?;
                        }
                        return true;
                    }
                }
                const is_enum = cg.enum_defs.contains(sym)
                    || (!cg.locals.contains(sym)
                        && !cg.global_var_types.contains(sym)
                        && sym.len > 0 && isAsciiUpper(sym[0])
                        && !cg.class_defs.contains(sym));
                let is_custom_method = false;
                if (eid := cg.enum_defs.get(sym)) {
                    const mids = cg.pool.getIdSlice(cg.pool.getEnum(eid).methods);
                    let mi: usize = 0;
                    while (mi < mids.len) : (mi += 1) {
                        if (std.mem.eql(u8, cg.astIdentText(cg.pool.getFunc(mids[mi]).ident), prop)) {
                            is_custom_method = true;
                            break;
                        }
                    }
                }
                if (is_enum
                    && !is_custom_method
                    && (std.mem.eql(u8, prop, "get") || std.mem.eql(u8, prop, "fromName") || std.mem.eql(u8, prop, "fromString"))
                    && aids.len == 1)
                {
                    let arg = emitExprToOwned(cg, aids[0])?;
                    out.appendFmt("{s}.get({s})", .{ sym, arg.asSlice() })?;
                    return true;
                }
                if (is_enum && std.mem.eql(u8, prop, "has") && aids.len == 1) {
                    let arg = emitExprToOwned(cg, aids[0])?;
                    out.appendFmt("{s}.has({s})", .{ sym, arg.asSlice() })?;
                    return true;
                }
                if (std.mem.eql(u8, sym, "Managed")) {
                    out.appendFmt("{s}.{s}(", .{ sym, prop })?;
                    let i: usize = 0;
                    while (i < aids.len) : (i += 1) {
                        if (i > 0) out.appendSlice(", ")?;
                        let gen_arg = emitExprToOwned(cg, aids[i])?;
                        let ty = inferCpType(cg, aids[i])?;
                        if (ty != NO_NODE) {
                            switch (cg.pool.getType(ty)) {
                                .BorrowType => |bt| { ty = bt.inner; },
                                else => {},
                            }
                        }
                        const is_managed = ty != NO_NODE && switch (cg.pool.getType(ty)) {
                            .Ref => |rid| std.mem.eql(u8, cg.astIdentText(rid), "Managed"),
                            else => false,
                        };
                        const gs = gen_arg.asSlice();
                        if (is_managed && (gs.len == 0 || (gs[0] != '&' && gs[0] != '*'))) {
                            out.appendByte('&')?;
                        }
                        out.appendSlice(gs)?;
                    }
                    out.appendByte(')')?;
                    return true;
                }
                if (!cg.has_imported_ptr && std.mem.eql(u8, sym, "Shared") && std.mem.eql(u8, prop, "new") && aids.len > 0) {
                    let arg = emitExprToOwned(cg, aids[0])?;
                    out.appendFmt(
                        "(blk: {{ const _val = {s}; const _T = @TypeOf(_val); if (comptime @typeInfo(_T) == .pointer) break :blk _val else {{ const _p = std.heap.page_allocator.create(_T) catch unreachable; _p.* = _val; break :blk _p; }} }})",
                        .{arg.asSlice()},
                    )?;
                    return true;
                }
                if (std.mem.eql(u8, sym, "Mutex") && std.mem.eql(u8, prop, "new")) {
                    if (aids.len == 0) {
                        out.appendSlice("CpBareMutex{}")?;
                    } else {
                        let arg = emitExprToOwned(cg, aids[0])?;
                        out.appendFmt("cp_make_mutex({s})", .{arg.asSlice()})?;
                    }
                    return true;
                }
                if (std.mem.eql(u8, sym, "RwLock") && std.mem.eql(u8, prop, "new")) {
                    if (aids.len == 0) {
                        out.appendSlice("CpBareRwLock{}")?;
                    } else {
                        let arg = emitExprToOwned(cg, aids[0])?;
                        out.appendFmt("cp_make_rwlock({s})", .{arg.asSlice()})?;
                    }
                    return true;
                }
                if (std.mem.eql(u8, sym, "Atomic") && std.mem.eql(u8, prop, "new")) {
                    if (aids.len == 0) {
                        out.appendSlice("cp_make_atomic(@as(i32, 0))")?;
                    } else {
                        let arg = emitExprToOwned(cg, aids[0])?;
                        out.appendFmt("cp_make_atomic({s})", .{arg.asSlice()})?;
                    }
                    return true;
                }
                if (std.mem.eql(u8, sym, "Math")) {
                    if (emitMathCall(cg, prop, aids, out)?) return true;
                }
            },
            else => {},
        }
    }

    // Sync closures: `.withLock` / `.withRead` / `.withWrite`
    if ((std.mem.eql(u8, prop, "withLock") || std.mem.eql(u8, prop, "withRead") || std.mem.eql(u8, prop, "withWrite"))
        && aids.len > 0)
    {
        switch (cg.pool.getExpr(aids[0])) {
            .Arrow => |aid| {
                const arrow = cg.pool.getArrowExpr(aid);
                let obj_code = emitExprToOwned(cg, mem.obj)?;
                const blk_id = cg.nextLambda();
                const lock_fn: []const u8 = if (std.mem.eql(u8, prop, "withLock"))
                    "lock"
                else if (std.mem.eql(u8, prop, "withRead"))
                    "lockShared"
                else
                    "lockExclusive";
                const unlock_fn: []const u8 = if (std.mem.eql(u8, prop, "withLock"))
                    "unlock"
                else if (std.mem.eql(u8, prop, "withRead"))
                    "unlockShared"
                else
                    "unlockExclusive";

                let param_bind = OwnedBytes.init(cg.alloc);
                let param_name_buf = OwnedBytes.init(cg.alloc);
                cg.pushScope()?;
                const pids = cg.pool.getIdSlice(arrow.params);
                if (pids.len > 0) {
                    switch (cg.pool.getPattern(pids[0])) {
                        .Ident => |pid| {
                            param_name_buf.appendSlice(cg.astIdentText(pid))?;
                            const param_name = param_name_buf.asSlice();
                            cg.inline_closure_params.put(param_name, 1)?;
                            param_bind.appendFmt("    const {s} = &(_target.data); _ = &{s};\n", .{ param_name, param_name })?;
                            if (raw_obj_ty != NO_NODE) {
                                switch (cg.pool.getType(raw_obj_ty)) {
                                    .Ref => |rid| {
                                        const rsym = cg.astIdentText(rid);
                                        let inner_sym: []const u8 = "";
                                        if (std.mem.startsWith(u8, rsym, "Mutex<") && rsym[rsym.len - 1] == '>') {
                                            inner_sym = rsym[6 .. rsym.len - 1];
                                        } else if (std.mem.startsWith(u8, rsym, "RwLock<") && rsym[rsym.len - 1] == '>') {
                                            inner_sym = rsym[7 .. rsym.len - 1];
                                        }
                                        if (inner_sym.len > 0) {
                                            let pty_str = OwnedBytes.init(cg.alloc);
                                            pty_str.appendFmt("*{s}", .{inner_sym})?;
                                            cg.setLocalZigType(param_name, pty_str.asSlice())?;
                                            const inner_tid = typeFromNameStatic(cg, inner_sym)?;
                                            const brw = cg.pool.pushType(TypeNode{
                                                BorrowType: BorrowTypeNode{
                                                    inner: inner_tid,
                                                    is_mut: !std.mem.eql(u8, prop, "withRead"),
                                                    lifetimes: IdRange.empty(),
                                                },
                                            })?;
                                            cg.setVarType(param_name, brw)?;
                                        }
                                    },
                                    else => {},
                                }
                            }
                        },
                        else => {},
                    }
                }

                switch (arrow.body) {
                    .Expr => |e| {
                        let body_expr = emitExprToOwned(cg, e)?;
                        out.appendFmt(
                            "(blk_sync_{d}: {{\n    const _target = if (comptime @typeInfo(@TypeOf({s})) == .pointer) ({s}) else &({s});\n    _target.raw.{s}();\n    defer _target.raw.{s}();\n{s}    break :blk_sync_{d} {s};\n}})",
                            .{
                                blk_id, obj_code.asSlice(), obj_code.asSlice(), obj_code.asSlice(),
                                lock_fn, unlock_fn, param_bind.asSlice(), blk_id, body_expr.asSlice(),
                            },
                        )?;
                    },
                    .Block => |b| {
                        const old_blk = cg.inline_closure_blk;
                        let blk_name = OwnedBytes.init(cg.alloc);
                        blk_name.appendFmt("blk_sync_{d}", .{blk_id})?;
                        cg.inline_closure_blk = cg.internStr(blk_name.asSlice())?;
                        const case_start = cg.current_case_content.content.len;
                        const case_nl = cg.current_case_content.newline_count;

                        const sids = cg.pool.getIdSlice(b.body);
                        let si: usize = 0;
                        while (si < sids.len) : (si += 1) {
                            emitStmt(cg, sids[si])?;
                        }
                        if (!blockReturnsValue(cg, b.body)) {
                            let brk = OwnedBytes.init(cg.alloc);
                            brk.appendFmt("break :blk_sync_{d} {{}};", .{blk_id})?;
                            cg.writeToCase(brk.asSlice())?;
                        }
                        let body_stmts = OwnedBytes.fromSlice(cg.alloc, cg.current_case_content.asSlice()[case_start..])?;
                        cg.current_case_content.content.truncate(case_start);
                        cg.current_case_content.newline_count = case_nl;
                        cg.inline_closure_blk = old_blk;

                        out.appendFmt(
                            "(blk_sync_{d}: {{\n    const _target = if (comptime @typeInfo(@TypeOf({s})) == .pointer) ({s}) else &({s});\n    _target.raw.{s}();\n    defer _target.raw.{s}();\n{s}{s}\n}})",
                            .{
                                blk_id, obj_code.asSlice(), obj_code.asSlice(), obj_code.asSlice(),
                                lock_fn, unlock_fn, param_bind.asSlice(), body_stmts.asSlice(),
                            },
                        )?;
                    },
                }

                if (!param_name_buf.isEmpty()) {
                    * = cg.inline_closure_params.remove(param_name_buf.asSlice());
                }
                cg.popScope();
                return true;
            },
            else => {},
        }
    }

    // Sync primitive methods
    let is_sync_type = false;
    if (raw_obj_ty != NO_NODE) {
        switch (cg.pool.getType(raw_obj_ty)) {
            .Ref => |id| {
                const sym = cg.astIdentText(id);
                is_sync_type = std.mem.eql(u8, sym, "Mutex")
                    || std.mem.startsWith(u8, sym, "Mutex<")
                    || std.mem.eql(u8, sym, "RwLock")
                    || std.mem.startsWith(u8, sym, "RwLock<")
                    || std.mem.eql(u8, sym, "Atomic")
                    || std.mem.startsWith(u8, sym, "Atomic<")
                    || std.mem.startsWith(u8, sym, "LockGuard<")
                    || std.mem.startsWith(u8, sym, "ReadGuard<")
                    || std.mem.startsWith(u8, sym, "WriteGuard<");
            },
            else => {},
        }
    }
    const is_sync_op = is_sync_type
        || ((std.mem.eql(u8, prop, "cas") || std.mem.eql(u8, prop, "compareAndSwap")) && aids.len == 2)
        || (std.mem.eql(u8, prop, "testAndSet") && aids.len <= 1)
        || ((std.mem.eql(u8, prop, "tryLock")
            || std.mem.eql(u8, prop, "isLocked")
            || std.mem.eql(u8, prop, "tryRead")
            || std.mem.eql(u8, prop, "tryWrite")
            || std.mem.eql(u8, prop, "isReadLocked")
            || std.mem.eql(u8, prop, "isWriteLocked")) && aids.len == 0)
        || (std.mem.eql(u8, prop, "release") && aids.len == 0 && isBuiltinRaiiType(cg, raw_obj_ty));
    if (is_sync_op) {
        let obj_raw = emitExprToOwned(cg, mem.obj)?;
        let obj_ty = inferZigExprType(cg, mem.obj)?;
        let obj_buf = OwnedBytes.init(cg.alloc);
        if (obj_ty.asSlice().len > 0 && obj_ty.asSlice()[0] == '?') {
            obj_buf.appendFmt("({s}).?", .{obj_raw.asSlice()})?;
        } else {
            obj_buf.appendSlice(obj_raw.asSlice())?;
        }
        const obj = obj_buf.asSlice();
        if ((std.mem.eql(u8, prop, "and") || std.mem.eql(u8, prop, "or") || std.mem.eql(u8, prop, "xor")) && aids.len >= 1) {
            let arg = emitExprToOwned(cg, aids[0])?;
            out.appendFmt(
                "(if (comptime @typeInfo(@TypeOf({s})) == .pointer) ({s}) else &({s})).@\"{s}\"({s})",
                .{ obj, obj, obj, prop, arg.asSlice() },
            )?;
            return true;
        }
        if ((std.mem.eql(u8, prop, "cas") || std.mem.eql(u8, prop, "compareAndSwap")) && aids.len >= 2) {
            let a0 = emitExprToOwned(cg, aids[0])?;
            let a1 = emitExprToOwned(cg, aids[1])?;
            out.appendFmt(
                "(if (comptime @typeInfo(@TypeOf({s})) == .pointer) ({s}) else &({s})).cas({s}, {s})",
                .{ obj, obj, obj, a0.asSlice(), a1.asSlice() },
            )?;
            return true;
        }
        if (std.mem.eql(u8, prop, "load")
            || std.mem.eql(u8, prop, "store")
            || std.mem.eql(u8, prop, "swap")
            || std.mem.eql(u8, prop, "add")
            || std.mem.eql(u8, prop, "sub")
            || std.mem.eql(u8, prop, "inc")
            || std.mem.eql(u8, prop, "dec")
            || std.mem.eql(u8, prop, "testAndSet")
            || std.mem.eql(u8, prop, "clear"))
        {
            out.appendFmt(
                "(if (comptime @typeInfo(@TypeOf({s})) == .pointer) ({s}) else &({s})).{s}(",
                .{ obj, obj, obj, prop },
            )?;
            let i: usize = 0;
            while (i < aids.len) : (i += 1) {
                if (i > 0) out.appendSlice(", ")?;
                let a = emitExprToOwned(cg, aids[i])?;
                out.appendSlice(a.asSlice())?;
            }
            out.appendByte(')')?;
            return true;
        }
        if ((std.mem.eql(u8, prop, "lock")
            || std.mem.eql(u8, prop, "unlock")
            || std.mem.eql(u8, prop, "tryLock")
            || std.mem.eql(u8, prop, "isLocked")
            || std.mem.eql(u8, prop, "read")
            || std.mem.eql(u8, prop, "write")
            || std.mem.eql(u8, prop, "tryRead")
            || std.mem.eql(u8, prop, "tryWrite")
            || std.mem.eql(u8, prop, "isReadLocked")
            || std.mem.eql(u8, prop, "isWriteLocked")
            || std.mem.eql(u8, prop, "release")) && aids.len == 0)
        {
            let raw_call = OwnedBytes.init(cg.alloc);
            raw_call.appendFmt(
                "(if (comptime @typeInfo(@TypeOf({s})) == .pointer) ({s}) else &({s})).{s}()",
                .{ obj, obj, obj, prop },
            )?;
            if (std.mem.eql(u8, prop, "release") && !cg.is_state_machine && mem.obj != NO_NODE) {
                switch (cg.pool.getExpr(mem.obj)) {
                    .Ident => |id| {
                        const sym = cg.astIdentText(id);
                        const vty = cg.var_types.get(sym) orelse NO_NODE;
                        if (!isRefcountedType(cg, vty)) {
                            if (owner := cg.resolveDropFlagVar(sym)) {
                                out.appendFmt(
                                    "(blk: {{ if (!__{s}_moved) {{ __{s}_moved = true; {s}; }} break :blk {{}}; }})",
                                    .{ owner, owner, raw_call.asSlice() },
                                )?;
                                return true;
                            }
                        }
                    },
                    else => {},
                }
            }
            out.appendSlice(raw_call.asSlice())?;
            return true;
        }
    }
    return false;
}

fn isJsonPrimType(s: []const u8): bool {
    const ps: [16]([]const u8) = [
        "i8", "u8", "i16", "u16", "i32", "u32", "i64", "u64",
        "i128", "u128", "isize", "usize", "f32", "f64", "bool", "string",
    ];
    let i: usize = 0;
    while (i < ps.len) : (i += 1) {
        if (std.mem.eql(u8, s, ps[i])) return true;
    }
    return false;
}

fn emitMathCall(
    cg: *Codegen,
    prop: []const u8,
    aids: []const u32,
    out: *OwnedBytes,
): RaiiColError!bool {
    if (std.mem.eql(u8, prop, "random")) {
        out.appendSlice("cp_math_random()")?;
        return true;
    }
    if (aids.len >= 1) {
        const unary_builtins: [12]([]const u8) = [
            "abs", "ceil", "floor", "round", "trunc", "sqrt",
            "sin", "cos", "tan", "exp", "log", "log10",
        ];
        let i: usize = 0;
        while (i < unary_builtins.len) : (i += 1) {
            if (std.mem.eql(u8, prop, unary_builtins[i])) {
                let a0 = emitExprToOwned(cg, aids[0])?;
                out.appendFmt("@{s}({s})", .{ prop, a0.asSlice() })?;
                return true;
            }
        }
        if (std.mem.eql(u8, prop, "log2")) {
            let a0 = emitExprToOwned(cg, aids[0])?;
            out.appendFmt("@log2({s})", .{a0.asSlice()})?;
            return true;
        }
        if (std.mem.eql(u8, prop, "asin") || std.mem.eql(u8, prop, "acos") || std.mem.eql(u8, prop, "atan")) {
            let a0 = emitExprToOwned(cg, aids[0])?;
            out.appendFmt("@import(\"std\").math.{s}({s})", .{ prop, a0.asSlice() })?;
            return true;
        }
    }
    if (aids.len >= 2) {
        if (std.mem.eql(u8, prop, "max") || std.mem.eql(u8, prop, "min")) {
            let a0 = emitExprToOwned(cg, aids[0])?;
            let a1 = emitExprToOwned(cg, aids[1])?;
            out.appendFmt("@{s}({s}, {s})", .{ prop, a0.asSlice(), a1.asSlice() })?;
            return true;
        }
        if (std.mem.eql(u8, prop, "pow")) {
            let a0 = emitExprToOwned(cg, aids[0])?;
            let a1 = emitExprToOwned(cg, aids[1])?;
            out.appendFmt("@import(\"std\").math.pow(f32, {s}, {s})", .{ a0.asSlice(), a1.asSlice() })?;
            return true;
        }
        if (std.mem.eql(u8, prop, "atan2")) {
            let a0 = emitExprToOwned(cg, aids[0])?;
            let a1 = emitExprToOwned(cg, aids[1])?;
            out.appendFmt("@import(\"std\").math.atan2({s}, {s})", .{ a0.asSlice(), a1.asSlice() })?;
            return true;
        }
    }
    return false;
}

// ============================================================================
// Pointer/Borrow & Expected Tuple / Fixed-Array / Field-Type Helpers
// ============================================================================

pub fn isPointerOrBorrowTypeResolved(cg: *Codegen, ty_id: TypeId): bool {
    return isPointerOrBorrowDepth(cg, ty_id, 0);
}

fn isPointerOrBorrowDepth(cg: *Codegen, ty_id: TypeId, depth: usize): bool {
    if (ty_id == NO_NODE || depth > 12) return false;
    switch (cg.pool.getType(ty_id)) {
        .BorrowType, .RawPtr, .ManyRawPtr, .CPtr => return true,
        .Optional => |inner| return isPointerOrBorrowDepth(cg, inner, depth + 1),
        .Aligned => |al| return isPointerOrBorrowDepth(cg, al.inner, depth + 1),
        .Ref => |id| {
            const sym = cg.astIdentText(id);
            if (ta_id := cg.type_aliases.get(sym)) {
                const target = cg.pool.getTypeAlias(ta_id).target_ty;
                const same_ref = target != NO_NODE && switch (cg.pool.getType(target)) {
                    .Ref => |tid| std.mem.eql(u8, cg.astIdentText(tid), sym),
                    else => false,
                };
                if (!same_ref) return isPointerOrBorrowDepth(cg, target, depth + 1);
            }
            return false;
        },
        else => return false,
    }
}

pub fn tryEmitMutCaptureAsPtr(
    cg: *Codegen,
    expr_id: ExprId,
    expected_ty: TypeId,
    out: *OwnedBytes,
): RaiiColError!bool {
    if (expr_id == NO_NODE || expected_ty == NO_NODE) return false;
    switch (cg.pool.getExpr(expr_id)) {
        .Ident => |id| {
            const sym = cg.astIdentText(id);
            const vty = cg.var_types.get(sym) orelse NO_NODE;
            if (cg.mut_borrow_loop_vars.contains(sym)
                && isPointerOrBorrowTypeResolved(cg, expected_ty)
                && !(vty != NO_NODE && isPointerOrBorrowTypeResolved(cg, vty)))
            {
                let esc = cg.resolveLocalZigName(sym)?;
                if (cg.locals.contains(sym)
                    && cg.is_state_machine
                    && !cg.inline_closure_params.contains(sym)
                    && !cg.block_locals.contains(sym))
                {
                    out.appendFmt("ctx.{s}", .{esc.asSlice()})?;
                } else {
                    out.appendSlice(esc.asSlice())?;
                }
                return true;
            }
        },
        else => {},
    }
    return false;
}

pub fn unwrapTargetTuple(cg: *Codegen, ty_id: TypeId): IdRange? {
    return unwrapTargetTupleDepth(cg, ty_id, 0);
}

fn unwrapTargetTupleDepth(cg: *Codegen, ty_id: TypeId, depth: usize): IdRange? {
    if (ty_id == NO_NODE || depth > 12) return null;
    switch (cg.pool.getType(ty_id)) {
        .Tuple => |elems| return elems,
        .Optional => |inner| return unwrapTargetTupleDepth(cg, inner, depth + 1),
        .ErrorUnion => |inner| return unwrapTargetTupleDepth(cg, inner, depth + 1),
        .ResultType => |rt| return unwrapTargetTupleDepth(cg, rt.ok_ty, depth + 1),
        .Ref => |id| {
            if (ta_id := cg.type_aliases.get(cg.astIdentText(id))) {
                return unwrapTargetTupleDepth(cg, cg.pool.getTypeAlias(ta_id).target_ty, depth + 1);
            }
            return null;
        },
        else => return null,
    }
}

pub fn unwrapTargetFixedArray(cg: *Codegen, ty_id: TypeId): FixedArrayType? {
    return unwrapTargetFixedArrayDepth(cg, ty_id, 0);
}

fn unwrapTargetFixedArrayDepth(cg: *Codegen, ty_id: TypeId, depth: usize): FixedArrayType? {
    if (ty_id == NO_NODE || depth > 12) return null;
    switch (cg.pool.getType(ty_id)) {
        .FixedArray => |fa| return fa,
        .Optional => |inner| return unwrapTargetFixedArrayDepth(cg, inner, depth + 1),
        .ErrorUnion => |inner| return unwrapTargetFixedArrayDepth(cg, inner, depth + 1),
        .ResultType => |rt| return unwrapTargetFixedArrayDepth(cg, rt.ok_ty, depth + 1),
        .Ref => |id| {
            if (ta_id := cg.type_aliases.get(cg.astIdentText(id))) {
                return unwrapTargetFixedArrayDepth(cg, cg.pool.getTypeAlias(ta_id).target_ty, depth + 1);
            }
            return null;
        },
        else => return null,
    }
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
    out: *OwnedBytes,
): RaiiColError!bool {
    const elems_range = unwrapTargetTuple(cg, target_ty) orelse return false;
    if (expr_id == NO_NODE) return false;
    switch (cg.pool.getExpr(expr_id)) {
        .Array => |items| {
            const elem_tys = cg.pool.getIdSlice(elems_range);
            const item_ids = cg.pool.getIdSlice(items);
            if (item_ids.len != elem_tys.len) return false;
            out.appendSlice(".{ ")?;
            let i: usize = 0;
            while (i < item_ids.len) : (i += 1) {
                if (i > 0) out.appendSlice(", ")?;
                const el = item_ids[i];
                const el_ty = elem_tys[i];
                if (emitExprWithExpectedTuple(cg, el, el_ty, out)?) {
                    continue;
                }
                if (emitExprWithExpectedFixedArray(cg, el, el_ty, out)?) {
                    continue;
                }
                const old_arr = cg.expected_array_elem_type;
                const old_fixed = cg.expected_fixed_array;
                const fixed_el = fixedOrVecElemType(cg, el_ty)?;
                if (fixed_el != NO_NODE) {
                    cg.expected_array_elem_type = fixed_el;
                    cg.expected_fixed_array = switch (cg.pool.getType(el_ty)) { .FixedArray => true, else => false };
                } else if (el_ty != NO_NODE) {
                    switch (cg.pool.getType(el_ty)) {
                        .Array => |arr_el| {
                            cg.expected_array_elem_type = arr_el;
                            cg.expected_fixed_array = false;
                        },
                        else => {
                            cg.expected_array_elem_type = NO_NODE;
                            cg.expected_fixed_array = false;
                        },
                    }
                } else {
                    cg.expected_array_elem_type = NO_NODE;
                    cg.expected_fixed_array = false;
                }
                let code = emitExprToOwned(cg, el)?;
                cg.expected_array_elem_type = old_arr;
                cg.expected_fixed_array = old_fixed;
                out.appendSlice(code.asSlice())?;
            }
            out.appendSlice(" }")?;
            return true;
        },
        else => return false,
    }
}

pub fn emitExprWithExpectedFixedArray(
    cg: *Codegen,
    expr_id: ExprId,
    target_ty: TypeId,
    out: *OwnedBytes,
): RaiiColError!bool {
    const fa = unwrapTargetFixedArray(cg, target_ty) orelse return false;
    if (expr_id == NO_NODE) return false;
    switch (cg.pool.getExpr(expr_id)) {
        .Array => |items| {
            const item_ids = cg.pool.getIdSlice(items);
            switch (fa.size) {
                .Literal => |exp_len| {
                    if (item_ids.len != exp_len) return false;
                },
                else => {},
            }
            let elem_zig = mapTypeToOwned(cg, fa.elem)?;
            out.appendByte('[')?;
            appendArraySize(cg, fa.size, out)?;
            out.appendByte(']')?;
            out.appendSlice(elem_zig.asSlice())?;
            if (item_ids.len == 0) {
                out.appendSlice("{}")?;
                return true;
            }
            out.appendSlice("{ ")?;
            let i: usize = 0;
            while (i < item_ids.len) : (i += 1) {
                if (i > 0) out.appendSlice(", ")?;
                const el = item_ids[i];
                if (emitExprWithExpectedFixedArray(cg, el, fa.elem, out)?) continue;
                if (emitExprWithExpectedTuple(cg, el, fa.elem, out)?) continue;
                const old_arr = cg.expected_array_elem_type;
                const old_fixed = cg.expected_fixed_array;
                const fixed_el = fixedOrVecElemType(cg, fa.elem)?;
                if (fixed_el != NO_NODE) {
                    cg.expected_array_elem_type = fixed_el;
                    cg.expected_fixed_array = switch (cg.pool.getType(fa.elem)) { .FixedArray => true, else => false };
                } else if (fa.elem != NO_NODE) {
                    switch (cg.pool.getType(fa.elem)) {
                        .Array => |arr_el| {
                            cg.expected_array_elem_type = arr_el;
                            cg.expected_fixed_array = false;
                        },
                        else => {
                            cg.expected_array_elem_type = NO_NODE;
                            cg.expected_fixed_array = false;
                        },
                    }
                } else {
                    cg.expected_array_elem_type = NO_NODE;
                    cg.expected_fixed_array = false;
                }
                let code = emitExprToOwned(cg, el)?;
                cg.expected_array_elem_type = old_arr;
                cg.expected_fixed_array = old_fixed;
                out.appendSlice(code.asSlice())?;
            }
            out.appendSlice(" }")?;
            return true;
        },
        .ArrayRepeat => |ar| {
            let elem_zig = mapTypeToOwned(cg, fa.elem)?;
            const old_arr = cg.expected_array_elem_type;
            const old_fixed = cg.expected_fixed_array;
            const fixed_el = fixedOrVecElemType(cg, fa.elem)?;
            if (fixed_el != NO_NODE) {
                cg.expected_array_elem_type = fixed_el;
                cg.expected_fixed_array = switch (cg.pool.getType(fa.elem)) { .FixedArray => true, else => false };
            } else if (fa.elem != NO_NODE) {
                switch (cg.pool.getType(fa.elem)) {
                    .Array => |arr_el| {
                        cg.expected_array_elem_type = arr_el;
                        cg.expected_fixed_array = false;
                    },
                    else => {
                        cg.expected_array_elem_type = NO_NODE;
                        cg.expected_fixed_array = false;
                    },
                }
            }
            let val_buf = OwnedBytes.init(cg.alloc);
            if (!emitExprWithExpectedFixedArray(cg, ar.val, fa.elem, &val_buf)?
                && !emitExprWithExpectedTuple(cg, ar.val, fa.elem, &val_buf)?)
            {
                let vc = emitExprToOwned(cg, ar.val)?;
                val_buf.appendSlice(vc.asSlice())?;
            }
            cg.expected_array_elem_type = NO_NODE;
            cg.expected_fixed_array = false;
            let count_code = emitExprToOwned(cg, ar.count)?;
            cg.expected_array_elem_type = old_arr;
            cg.expected_fixed_array = old_fixed;
            out.appendFmt(
                "@as([{s}]{s}, @splat(@as({s}, {s})))",
                .{ count_code.asSlice(), elem_zig.asSlice(), elem_zig.asSlice(), val_buf.asSlice() },
            )?;
            return true;
        },
        else => return false,
    }
}

pub fn emitExprWithExpectedFieldType(
    cg: *Codegen,
    expr_id: ExprId,
    field_ty: TypeId,
    out: *OwnedBytes,
): RaiiColError!void {
    const is_void_ty = field_ty != NO_NODE && switch (cg.pool.getType(field_ty)) {
        .Void => true,
        .Ref => |id| std.mem.eql(u8, cg.astIdentText(id), "void"),
        else => false,
    };
    const is_empty_obj = expr_id != NO_NODE && switch (cg.pool.getExpr(expr_id)) {
        .Object => |fs| fs.len == 0,
        else => false,
    };
    if (is_void_ty && is_empty_obj) {
        out.appendSlice("{}")?;
        return;
    }
    if (tryEmitMutCaptureAsPtr(cg, expr_id, field_ty, out)?) return;
    if (emitExprWithExpectedFixedArray(cg, expr_id, field_ty, out)?) return;
    if (emitExprWithExpectedTuple(cg, expr_id, field_ty, out)?) return;

    const old_arr = cg.expected_array_elem_type;
    const old_fixed = cg.expected_fixed_array;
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
    let code = emitExprToOwned(cg, expr_id)?;
    cg.expected_array_elem_type = old_arr;
    cg.expected_fixed_array = old_fixed;
    out.appendSlice(code.asSlice())?;
}

pub fn emitExprForParam(
    cg: *Codegen,
    arg_id: ExprId,
    param_ty: TypeId,
    out: *OwnedBytes,
): RaiiColError!void {
    if (param_ty != NO_NODE) {
        const is_void = switch (cg.pool.getType(param_ty)) { .Void => true, else => false };
        const is_empty_obj = arg_id != NO_NODE && switch (cg.pool.getExpr(arg_id)) { .Object => |fs| fs.len == 0, else => false };
        if (is_void && is_empty_obj) {
            out.appendSlice("{}")?;
            return;
        }
        if (tryEmitMutCaptureAsPtr(cg, arg_id, param_ty, out)?) return;
        if (emitExprWithExpectedFixedArray(cg, arg_id, param_ty, out)?) return;
        if (emitExprWithExpectedTuple(cg, arg_id, param_ty, out)?) return;
    }
    let code = emitExprToOwned(cg, arg_id)?;
    out.appendSlice(code.asSlice())?;
}

// ============================================================================
// Void-Value Zig Map Detection
// ============================================================================

fn zigMapValIndex(map_name: []const u8): usize? {
    if (std.mem.eql(u8, map_name, "StringHashMap")
        || std.mem.eql(u8, map_name, "StringHashMapUnmanaged")
        || std.mem.eql(u8, map_name, "StringArrayHashMap")
        || std.mem.eql(u8, map_name, "StringArrayHashMapUnmanaged"))
    {
        return 0;
    }
    if (std.mem.eql(u8, map_name, "AutoHashMap")
        || std.mem.eql(u8, map_name, "AutoHashMapUnmanaged")
        || std.mem.eql(u8, map_name, "AutoArrayHashMap")
        || std.mem.eql(u8, map_name, "AutoArrayHashMapUnmanaged")
        || std.mem.eql(u8, map_name, "ArrayHashMap")
        || std.mem.eql(u8, map_name, "ArrayHashMapUnmanaged")
        || std.mem.eql(u8, map_name, "HashMap")
        || std.mem.eql(u8, map_name, "HashMapUnmanaged"))
    {
        return 1;
    }
    return null;
}

pub fn isVoidValueZigMapTypeStr(ty_str: []const u8): bool {
    let s = std.mem.trim(u8, ty_str, " \t\r\n");
    while (s.len > 0 && s[0] == '*') s = s[1..];
    if (std.mem.startsWith(u8, s, "const ")) s = s[6..];
    s = std.mem.trim(u8, s, " \t\r\n");
    const open = std.mem.indexOfScalar(u8, s, '(') orelse return false;
    const close = std.mem.lastIndexOfScalar(u8, s, ')') orelse return false;
    if (close <= open) return false;
    const head = s[0..open];
    const map_name = if (dot := std.mem.lastIndexOfScalar(u8, head, '.')) head[dot + 1 ..] else head;
    const val_idx = zigMapValIndex(map_name) orelse return false;
    const inner = s[open + 1 .. close];
    let depth: usize = 0;
    let arg_idx: usize = 0;
    let start: usize = 0;
    let i: usize = 0;
    while (i < inner.len) : (i += 1) {
        const ch = inner[i];
        if (ch == '(' || ch == '{' || ch == '[' || ch == '<') {
            depth += 1;
        } else if (ch == ')' || ch == '}' || ch == ']' || ch == '>') {
            if (depth > 0) depth -= 1;
        } else if (ch == ',' && depth == 0) {
            if (arg_idx == val_idx) {
                return std.mem.eql(u8, std.mem.trim(u8, inner[start..i], " \t\r\n"), "void");
            }
            arg_idx += 1;
            start = i + 1;
        }
    }
    if (arg_idx == val_idx) {
        return std.mem.eql(u8, std.mem.trim(u8, inner[start..], " \t\r\n"), "void");
    }
    return false;
}

pub fn isVoidValueZigMapType(cg: *Codegen, ty_id: TypeId): RaiiColError!bool {
    let cur = ty_id;
    let guard: usize = 0;
    while (cur != NO_NODE && guard < 12) : (guard += 1) {
        switch (cg.pool.getType(cur)) {
            .BorrowType => |bt| { cur = bt.inner; },
            .RawPtr => |rp| { cur = rp.inner; },
            .Shared => |inner| { cur = inner; },
            .Optional => |inner| { cur = inner; },
            else => break,
        }
    }
    if (cur == NO_NODE) return false;
    switch (cg.pool.getType(cur)) {
        .Ref => |id| {
            const sym = cg.astIdentText(id);
            if (cg.void_value_zig_maps.contains(sym)) return true;
            if (ta_id := cg.type_aliases.get(sym)) {
                let mapped = mapTypeToOwned(cg, cg.pool.getTypeAlias(ta_id).target_ty)?;
                if (isVoidValueZigMapTypeStr(mapped.asSlice())) return true;
            }
        },
        else => {},
    }
    let mapped = mapTypeToOwned(cg, cur)?;
    return isVoidValueZigMapTypeStr(mapped.asSlice());
}

pub fn isVoidValueZigMapCall(cg: *Codegen, call: CallExpr): bool {
    if (call.callee == NO_NODE) return false;
    switch (cg.pool.getExpr(call.callee)) {
        .Member => |mid| {
            const mem = cg.pool.getMemberExpr(mid);
            const val_idx = zigMapValIndex(cg.astIdentText(mem.prop)) orelse return false;
            const aids = cg.pool.getIdSlice(call.args);
            if (val_idx >= aids.len) return false;
            switch (cg.pool.getExpr(aids[val_idx])) {
                .Ident => |id| return std.mem.eql(u8, cg.astIdentText(id), "void"),
                .TypeVal => |tv| return tv.target_ty != NO_NODE && switch (cg.pool.getType(tv.target_ty)) { .Void => true, else => false },
                else => return false,
            }
        },
        else => return false,
    }
}

pub fn isVoidValueZigMapInit(cg: *Codegen, expr_id: ExprId): bool {
    if (expr_id == NO_NODE) return false;
    switch (cg.pool.getExpr(expr_id)) {
        .Call => |c| {
            if (isVoidValueZigMapCall(cg, c)) return true;
            if (c.callee != NO_NODE) {
                switch (cg.pool.getExpr(c.callee)) {
                    .Member => |mid| {
                        const m = cg.pool.getMemberExpr(mid);
                        if (std.mem.eql(u8, cg.astIdentText(m.prop), "init")) {
                            return isVoidValueZigMapInit(cg, m.obj);
                        }
                    },
                    else => {},
                }
            }
            return false;
        },
        .Member => |mid| {
            const m = cg.pool.getMemberExpr(mid);
            if (std.mem.eql(u8, cg.astIdentText(m.prop), "empty")) {
                return isVoidValueZigMapInit(cg, m.obj);
            }
            return false;
        },
        .Ident => |id| return cg.void_value_zig_maps.contains(cg.astIdentText(id)),
        else => return false,
    }
}

pub fn isVoidValueZigMapReceiver(cg: *Codegen, obj: ExprId): RaiiColError!bool {
    if (obj == NO_NODE) return false;
    switch (cg.pool.getExpr(obj)) {
        .Ident => |id| {
            const sym = cg.astIdentText(id);
            if (cg.void_value_zig_maps.contains(sym)) return true;
            const vty = cg.var_types.get(sym) orelse NO_NODE;
            if (vty != NO_NODE && isVoidValueZigMapType(cg, vty)?) return true;
            if (zty := cg.getLocalZigType(sym)) {
                if (isVoidValueZigMapTypeStr(zty)) return true;
            }
        },
        else => {},
    }
    const ty = inferCpType(cg, obj)?;
    if (ty != NO_NODE && isVoidValueZigMapType(cg, ty)?) return true;
    return false;
}
