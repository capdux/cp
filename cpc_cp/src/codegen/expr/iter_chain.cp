// cpc_cp/src/codegen/expr/iter_chain.cp
// 1:1 lossless port of `cpc/src/codegen/expr/iter_chain.rs`.
// Zero-cost Rust-style iterator chain fusion (`.iter()` / `.iterMut()` +
// `.enumerate()` / `.filter()` / `.map()` / `.rev()` / `.skip()` / `.take()` / `.zip()` +
// `.fold()` / `.any()` / `.all()` / `.find()` / `.position()` / `.count()` /
// `.sum()` / `.min()` / `.max()` / `.forEach()`).

import std from "std";
import { OwnedBytes, ManagedVec, RaiiColError } from "cap:col";
import { NO_NODE } from "../../span.cp";
import {
    ExprId, StmtId, BinaryOp, CallExpr, ArrowBody, VarDeclKind,
} from "../../ast.cp";
import { appendEscapedZigIdent } from "../zig_escape.cp";
import { Codegen, CgStr } from "../state.cp";
import { mapTypeToZig } from "../types_map.cp";
import { emitStmt } from "../stmt.cp";
import { emitExprToOwned } from "./mod.cp";

enum IterAdapter {
    Enumerate,
    Filter: ExprId,
    Map: ExprId,
    Rev,
    Skip: ExprId,
    Take: ExprId,
    Zip: ExprId,
}

struct FoldArgs {
    init_expr: ExprId = NO_NODE,
    fn_expr: ExprId = NO_NODE,
}

enum IterTerminal {
    Fold: FoldArgs,
    Any: ExprId,
    All: ExprId,
    Find: ExprId,
    Position: ExprId,
    Count,
    Sum,
    Min,
    Max,
    ForEach: ExprId,
}

fn nextIterId(cg: *Codegen): u32 {
    return cg.nextTmp();
}

/// Lowers a single statement inside an inlined iterator lambda block, rewriting
/// `Stmt.Return` into `break :<label> <val>;` so zero-allocation inlining works
/// with multi-statement blocks, early returns, and local variable captures.
fn emitInlinedStmt(
    cg: *Codegen,
    stmt_id: StmtId,
    label: []const u8,
    out: *OwnedBytes,
): RaiiColError!void {
    if (stmt_id == NO_NODE) return;
    switch (cg.pool.getStmt(stmt_id)) {
        .Return => |r| {
            if (r.arg != NO_NODE) {
                let val = emitExprToOwned(cg, r.arg)?;
                out.appendFmt("break :{s} {s}; ", .{ label, val.asSlice() })?;
            } else {
                out.appendFmt("break :{s} {{}}; ", .{label})?;
            }
        },
        .Block => |blk| {
            out.appendSlice("{ ")?;
            const sids = cg.pool.getIdSlice(blk.body);
            let i: usize = 0;
            while (i < sids.len) : (i += 1) {
                emitInlinedStmt(cg, sids[i], label, out)?;
            }
            out.appendSlice("} ")?;
        },
        .If => |if_id| {
            const if_stmt = cg.pool.getIfStmt(if_id);
            let cond = emitExprToOwned(cg, if_stmt.cond)?;
            if (cap := if_stmt.capture) {
                const ptr_prefix: []const u8 = if (if_stmt.is_ptr_capture) "*" else "";
                out.appendFmt("if ({s}) |{s}{s}| {{ ", .{
                    cond.asSlice(),
                    ptr_prefix,
                    cg.astIdentText(cap),
                })?;
            } else {
                out.appendFmt("if ({s}) {{ ", .{cond.asSlice()})?;
            }
            emitInlinedStmt(cg, if_stmt.cons, label, out)?;
            out.appendSlice("} ")?;
            if (if_stmt.alt != NO_NODE) {
                out.appendSlice("else { ")?;
                emitInlinedStmt(cg, if_stmt.alt, label, out)?;
                out.appendSlice("} ")?;
            }
        },
        .Var => |vid| {
            const v = cg.pool.getVarDecl(vid);
            const kw: []const u8 = if (v.kind == VarDeclKind.Const) "const" else "var";
            if (v.pat != NO_NODE) {
                switch (cg.pool.getPattern(v.pat)) {
                    .Ident => |id| {
                        out.appendSlice(kw)?;
                        out.appendByte(' ')?;
                        appendEscapedZigIdent(out, cg.astIdentText(id))?;
                        if (v.ty != NO_NODE) {
                            out.appendSlice(": ")?;
                            mapTypeToZig(cg, v.ty, out)?;
                        }
                        out.appendSlice(" = ")?;
                        if (v.init_expr != NO_NODE) {
                            let init_s = emitExprToOwned(cg, v.init_expr)?;
                            out.appendSlice(init_s.asSlice())?;
                        } else {
                            out.appendSlice("undefined")?;
                        }
                        out.appendSlice("; ")?;
                    },
                    else => {},
                }
            }
        },
        .Expr => |eid| {
            let code = emitExprToOwned(cg, eid)?;
            let is_assign = false;
            if (eid != NO_NODE) {
                switch (cg.pool.getExpr(eid)) {
                    .Bin => |b| {
                        is_assign = b.op == BinaryOp.Assign;
                    },
                    else => {},
                }
            }
            if (is_assign) {
                out.appendFmt("{s}; ", .{code.asSlice()})?;
            } else {
                out.appendFmt("_ = {s}; ", .{code.asSlice()})?;
            }
        },
        else => {
            const case_start = cg.current_case_content.content.len;
            const case_nl = cg.current_case_content.newline_count;
            const out_start = cg.output.content.len;
            const out_nl = cg.output.newline_count;
            emitStmt(cg, stmt_id)?;
            if (cg.current_case_content.content.len > case_start) {
                out.appendSlice(cg.current_case_content.asSlice()[case_start..])?;
                cg.current_case_content.content.truncate(case_start);
                cg.current_case_content.newline_count = case_nl;
            } else if (cg.output.content.len > out_start) {
                out.appendSlice(cg.output.asSlice()[out_start..])?;
                cg.output.content.truncate(out_start);
                cg.output.newline_count = out_nl;
            }
            out.appendByte(' ')?;
        },
    }
}

fn emitIterFnCall(
    cg: *Codegen,
    fn_expr: ExprId,
    args: []const ([]const u8),
    out: *OwnedBytes,
): RaiiColError!void {
    if (fn_expr != NO_NODE) {
        switch (cg.pool.getExpr(fn_expr)) {
            .Arrow => |aid| {
                const arrow = cg.pool.getArrowExpr(aid);
                const fn_id = nextIterId(cg);
                let label_buf = OwnedBytes.init(cg.alloc);
                label_buf.appendFmt("__cp_ifn_{d}", .{fn_id})?;
                const label = label_buf.asSlice();

                cg.pushScope()?;
                defer cg.popScope();

                out.appendFmt("({s}: {{ ", .{label})?;
                const pids = cg.pool.getIdSlice(arrow.params);
                let idx: usize = 0;
                while (idx < pids.len) : (idx += 1) {
                    if (idx < args.len) {
                        const arg_expr = args[idx];
                        switch (cg.pool.getPattern(pids[idx])) {
                            .Ident => |id| {
                                const sym = cg.astIdentText(id);
                                if (std.mem.eql(u8, sym, "_")) {
                                    out.appendFmt("_ = {s}; ", .{arg_expr})?;
                                } else {
                                    let zig_id = cg.bindLocalZigName(sym)?;
                                    out.appendFmt("const {s} = {s}; ", .{ zig_id.asSlice(), arg_expr })?;
                                }
                            },
                            else => {
                                out.appendFmt("_ = {s}; ", .{arg_expr})?;
                            },
                        }
                    }
                }
                switch (arrow.body) {
                    .Expr => |e| {
                        let val = emitExprToOwned(cg, e)?;
                        out.appendFmt("break :{s} {s}; ", .{ label, val.asSlice() })?;
                    },
                    .Block => |blk| {
                        const sids = cg.pool.getIdSlice(blk.body);
                        let si: usize = 0;
                        while (si < sids.len) : (si += 1) {
                            emitInlinedStmt(cg, sids[si], label, out)?;
                        }
                        let ends_with_ret = false;
                        if (sids.len > 0) {
                            switch (cg.pool.getStmt(sids[sids.len - 1])) {
                                .Return => {
                                    ends_with_ret = true;
                                },
                                else => {},
                            }
                        }
                        if (!ends_with_ret) {
                            out.appendFmt("break :{s} {{}}; ", .{label})?;
                        }
                    },
                }
                out.appendSlice("})")?;
                return;
            },
            else => {},
        }
    }

    let callee = emitExprToOwned(cg, fn_expr)?;
    out.appendSlice(callee.asSlice())?;
    out.appendByte('(')?;
    let i: usize = 0;
    while (i < args.len) : (i += 1) {
        if (i > 0) out.appendSlice(", ")?;
        out.appendSlice(args[i])?;
    }
    out.appendByte(')')?;
}

fn normalizeSliceExpr(
    cg: *Codegen,
    expr_id: ExprId,
    src_var: []const u8,
    sl_var: []const u8,
    is_mut: bool,
    out: *OwnedBytes,
): RaiiColError!void {
    let target = expr_id;
    // Allow `.zip(other.iter())` or `.zip(other)` seamlessly.
    if (expr_id != NO_NODE) {
        switch (cg.pool.getExpr(expr_id)) {
            .Call => |c| {
                if (c.args.len == 0 && c.callee != NO_NODE) {
                    switch (cg.pool.getExpr(c.callee)) {
                        .Member => |mid| {
                            const m = cg.pool.getMemberExpr(mid);
                            const prop = cg.astIdentText(m.prop);
                            if (std.mem.eql(u8, prop, "iter") || std.mem.eql(u8, prop, "iterMut")) {
                                target = m.obj;
                            }
                        },
                        else => {},
                    }
                }
            },
            else => {},
        }
    }
    let base_code = emitExprToOwned(cg, target)?;
    const kw: []const u8 = if (is_mut) "var" else "const";
    out.appendFmt(
        "{s} {s} = {s}; const {s} = if (comptime @typeInfo(@TypeOf({s})) == .@\"struct\" and @hasField(@TypeOf({s}), \"items\")) {s}.items else if (comptime @typeInfo(@TypeOf({s})) == .array) {s}[0..] else {s}; ",
        .{
            kw,
            src_var,
            base_code.asSlice(),
            sl_var,
            src_var,
            src_var,
            src_var,
            src_var,
            src_var,
            src_var,
        },
    )?;
}

/// Detects and fuses a zero-cost Rust-style iterator chain rooted at `<slice>.iter()`
/// or `<slice>.iterMut()`. Returns `true` and appends Zig code to `out` when matched.
pub fn tryEmitIterChain(
    cg: *Codegen,
    call: CallExpr,
    out: *OwnedBytes,
): RaiiColError!bool {
    if (call.callee == NO_NODE) return false;
    let term_mid: u32 = NO_NODE;
    switch (cg.pool.getExpr(call.callee)) {
        .Member => |mid| {
            term_mid = mid;
        },
        else => return false,
    }
    const term_mem = cg.pool.getMemberExpr(term_mid);
    const prop = cg.astIdentText(term_mem.prop);
    const aids = cg.pool.getIdSlice(call.args);

    let terminal_opt: IterTerminal? = null;
    if (std.mem.eql(u8, prop, "fold") && aids.len == 2) {
        terminal_opt = IterTerminal{ Fold: FoldArgs{ init_expr: aids[0], fn_expr: aids[1] } };
    } else if (std.mem.eql(u8, prop, "any") && aids.len == 1) {
        terminal_opt = IterTerminal{ Any: aids[0] };
    } else if (std.mem.eql(u8, prop, "all") && aids.len == 1) {
        terminal_opt = IterTerminal{ All: aids[0] };
    } else if (std.mem.eql(u8, prop, "find") && aids.len == 1) {
        terminal_opt = IterTerminal{ Find: aids[0] };
    } else if (std.mem.eql(u8, prop, "position") && aids.len == 1) {
        terminal_opt = IterTerminal{ Position: aids[0] };
    } else if (std.mem.eql(u8, prop, "count") && aids.len == 0) {
        terminal_opt = IterTerminal.Count;
    } else if (std.mem.eql(u8, prop, "sum") && aids.len == 0) {
        terminal_opt = IterTerminal.Sum;
    } else if (std.mem.eql(u8, prop, "min") && aids.len == 0) {
        terminal_opt = IterTerminal.Min;
    } else if (std.mem.eql(u8, prop, "max") && aids.len == 0) {
        terminal_opt = IterTerminal.Max;
    } else if (std.mem.eql(u8, prop, "forEach") && aids.len == 1) {
        terminal_opt = IterTerminal{ ForEach: aids[0] };
    } else {
        return false;
    }
    const terminal = terminal_opt orelse return false;

    let adapters = ManagedVec<IterAdapter>.init(cg.alloc);
    let cursor = term_mem.obj;
    let base_expr: ExprId = NO_NODE;
    let is_mut = false;
    while (true) {
        if (cursor == NO_NODE) return false;
        switch (cg.pool.getExpr(cursor)) {
            .Call => |c| {
                if (c.callee == NO_NODE) return false;
                let cmid: u32 = NO_NODE;
                switch (cg.pool.getExpr(c.callee)) {
                    .Member => |mid| {
                        cmid = mid;
                    },
                    else => return false,
                }
                const m = cg.pool.getMemberExpr(cmid);
                const mp = cg.astIdentText(m.prop);
                const caids = cg.pool.getIdSlice(c.args);
                if (std.mem.eql(u8, mp, "iter") && caids.len == 0) {
                    base_expr = m.obj;
                    is_mut = false;
                    break;
                } else if (std.mem.eql(u8, mp, "iterMut") && caids.len == 0) {
                    base_expr = m.obj;
                    is_mut = true;
                    break;
                } else if (std.mem.eql(u8, mp, "enumerate") && caids.len == 0) {
                    adapters.push(IterAdapter.Enumerate)?;
                } else if (std.mem.eql(u8, mp, "filter") && caids.len == 1) {
                    adapters.push(IterAdapter{ Filter: caids[0] })?;
                } else if (std.mem.eql(u8, mp, "map") && caids.len == 1) {
                    adapters.push(IterAdapter{ Map: caids[0] })?;
                } else if (std.mem.eql(u8, mp, "rev") && caids.len == 0) {
                    adapters.push(IterAdapter.Rev)?;
                } else if (std.mem.eql(u8, mp, "skip") && caids.len == 1) {
                    adapters.push(IterAdapter{ Skip: caids[0] })?;
                } else if (std.mem.eql(u8, mp, "take") && caids.len == 1) {
                    adapters.push(IterAdapter{ Take: caids[0] })?;
                } else if (std.mem.eql(u8, mp, "zip") && caids.len == 1) {
                    adapters.push(IterAdapter{ Zip: caids[0] })?;
                } else {
                    return false;
                }
                cursor = m.obj;
            },
            else => return false,
        }
    }

    // Reverse adapters to outer->inner pipeline order.
    let lo: usize = 0;
    let hi = adapters.len;
    while (lo + 1 < hi) {
        const tmp = adapters.items[lo];
        adapters.items[lo] = adapters.items[hi - 1];
        adapters.items[hi - 1] = tmp;
        lo += 1;
        hi -= 1;
    }

    const id = nextIterId(cg);
    let lbl_buf = OwnedBytes.init(cg.alloc);
    lbl_buf.appendFmt("__cp_it_{d}", .{id})?;
    const lbl = lbl_buf.asSlice();

    let src_buf = OwnedBytes.init(cg.alloc);
    src_buf.appendFmt("__cp_src_{d}", .{id})?;
    const src_var = src_buf.asSlice();

    let sl_buf = OwnedBytes.init(cg.alloc);
    sl_buf.appendFmt("__cp_sl_{d}", .{id})?;
    const sl_var = sl_buf.asSlice();

    let idx_buf = OwnedBytes.init(cg.alloc);
    idx_buf.appendFmt("__cp_i_{d}", .{id})?;
    const idx_var = idx_buf.asSlice();

    let rev_count: usize = 0;
    let ai: usize = 0;
    while (ai < adapters.len) : (ai += 1) {
        switch (adapters.items[ai]) {
            .Rev => {
                rev_count += 1;
            },
            else => {},
        }
    }
    const is_rev = (rev_count % 2) == 1;

    out.appendFmt("({s}: {{ ", .{lbl})?;
    normalizeSliceExpr(cg, base_expr, src_var, sl_var, is_mut, out)?;

    // Pre-loop state for adapters (enumerate / skip / take / zip).
    let adapter_states = ManagedVec<CgStr>.init(cg.alloc);
    adapter_states.reserve(adapters.len)?;
    let k: usize = 0;
    while (k < adapters.len) : (k += 1) {
        switch (adapters.items[k]) {
            .Enumerate => {
                let ev_buf = OwnedBytes.init(cg.alloc);
                ev_buf.appendFmt("__cp_en_{d}_{d}", .{ id, k })?;
                out.appendFmt("var {s}: usize = 0; ", .{ev_buf.asSlice()})?;
                adapter_states.push(cg.internStr(ev_buf.asSlice())?)?;
            },
            .Skip => |n_expr| {
                let sv_buf = OwnedBytes.init(cg.alloc);
                sv_buf.appendFmt("__cp_sk_{d}_{d}", .{ id, k })?;
                let lim_buf = OwnedBytes.init(cg.alloc);
                lim_buf.appendFmt("__cp_skl_{d}_{d}", .{ id, k })?;
                let n_code = emitExprToOwned(cg, n_expr)?;
                out.appendFmt(
                    "var {s}: usize = 0; const {s}: usize = @intCast({s}); ",
                    .{ sv_buf.asSlice(), lim_buf.asSlice(), n_code.asSlice() },
                )?;
                adapter_states.push(cg.internStr(sv_buf.asSlice())?)?;
            },
            .Take => |n_expr| {
                let tv_buf = OwnedBytes.init(cg.alloc);
                tv_buf.appendFmt("__cp_tk_{d}_{d}", .{ id, k })?;
                let lim_buf = OwnedBytes.init(cg.alloc);
                lim_buf.appendFmt("__cp_tkl_{d}_{d}", .{ id, k })?;
                let n_code = emitExprToOwned(cg, n_expr)?;
                out.appendFmt(
                    "var {s}: usize = 0; const {s}: usize = @intCast({s}); ",
                    .{ tv_buf.asSlice(), lim_buf.asSlice(), n_code.asSlice() },
                )?;
                adapter_states.push(cg.internStr(tv_buf.asSlice())?)?;
            },
            .Zip => |other_expr| {
                let zsrc_buf = OwnedBytes.init(cg.alloc);
                zsrc_buf.appendFmt("__cp_zsrc_{d}_{d}", .{ id, k })?;
                let zsl_buf = OwnedBytes.init(cg.alloc);
                zsl_buf.appendFmt("__cp_zsl_{d}_{d}", .{ id, k })?;
                let zi_buf = OwnedBytes.init(cg.alloc);
                zi_buf.appendFmt("__cp_zi_{d}_{d}", .{ id, k })?;
                normalizeSliceExpr(cg, other_expr, zsrc_buf.asSlice(), zsl_buf.asSlice(), false, out)?;
                out.appendFmt("var {s}: usize = 0; ", .{zi_buf.asSlice()})?;
                adapter_states.push(cg.internStr(zsl_buf.asSlice())?)?;
            },
            else => {
                adapter_states.push(CgStr.empty())?;
            },
        }
    }

    // Comptime element type probe for sum / min / max (works even on empty slices & after .map()).
    const needs_elem_type = switch (terminal) {
        .Sum, .Min, .Max => true,
        else => false,
    };
    let elem_ty_buf = OwnedBytes.init(cg.alloc);
    elem_ty_buf.appendFmt("__cp_ElemT_{d}", .{id})?;
    const elem_ty_var = elem_ty_buf.asSlice();
    if (needs_elem_type) {
        let probe_lbl_buf = OwnedBytes.init(cg.alloc);
        probe_lbl_buf.appendFmt("__cp_probe_{d}", .{id})?;
        const probe_lbl = probe_lbl_buf.asSlice();
        out.appendFmt("const {s} = @TypeOf({s}: {{ ", .{ elem_ty_var, probe_lbl })?;

        let pv_buf = OwnedBytes.init(cg.alloc);
        pv_buf.appendFmt("__cp_pv0_{d}", .{id})?;
        if (is_mut) {
            out.appendFmt(
                "var __cp_z0_{d} = std.mem.zeroes(std.meta.Elem(@TypeOf({s}))); const {s} = &__cp_z0_{d}; ",
                .{ id, sl_var, pv_buf.asSlice(), id },
            )?;
        } else {
            out.appendFmt(
                "const {s} = std.mem.zeroes(std.meta.Elem(@TypeOf({s}))); ",
                .{ pv_buf.asSlice(), sl_var },
            )?;
        }

        let pk: usize = 0;
        while (pk < adapters.len) : (pk += 1) {
            let next_pv_buf = OwnedBytes.init(cg.alloc);
            next_pv_buf.appendFmt("__cp_pv{d}_{d}", .{ pk + 1, id })?;
            switch (adapters.items[pk]) {
                .Enumerate => {
                    out.appendFmt(
                        "const {s} = .{{ .index = @as(usize, 0), .value = {s} }}; ",
                        .{ next_pv_buf.asSlice(), pv_buf.asSlice() },
                    )?;
                    pv_buf.clear();
                    pv_buf.appendSlice(next_pv_buf.asSlice())?;
                },
                .Map => |f_expr| {
                    let mapped = OwnedBytes.init(cg.alloc);
                    const one_arg: [1]([]const u8) = [pv_buf.asSlice()];
                    emitIterFnCall(cg, f_expr, &one_arg, &mapped)?;
                    out.appendFmt("const {s} = {s}; ", .{ next_pv_buf.asSlice(), mapped.asSlice() })?;
                    pv_buf.clear();
                    pv_buf.appendSlice(next_pv_buf.asSlice())?;
                },
                .Zip => {
                    const zsl = cg.strSlice(adapter_states.items[pk]);
                    out.appendFmt(
                        "const {s} = .{{ .first = {s}, .second = std.mem.zeroes(std.meta.Elem(@TypeOf({s}))) }}; ",
                        .{ next_pv_buf.asSlice(), pv_buf.asSlice(), zsl },
                    )?;
                    pv_buf.clear();
                    pv_buf.appendSlice(next_pv_buf.asSlice())?;
                },
                else => {},
            }
        }
        out.appendFmt("break :{s} {s}; }}); ", .{ probe_lbl, pv_buf.asSlice() })?;
    }

    // Pre-loop accumulator for terminal.
    let acc_buf = OwnedBytes.init(cg.alloc);
    acc_buf.appendFmt("__cp_acc_{d}", .{id})?;
    const acc_var = acc_buf.asSlice();
    switch (terminal) {
        .Fold => |fa| {
            let init_code = emitExprToOwned(cg, fa.init_expr)?;
            out.appendFmt("var {s} = {s}; ", .{ acc_var, init_code.asSlice() })?;
        },
        .Any => {
            out.appendFmt("var {s}: bool = false; ", .{acc_var})?;
        },
        .All => {
            out.appendFmt("var {s}: bool = true; ", .{acc_var})?;
        },
        .Position => {
            out.appendFmt("var {s}: usize = 0; ", .{acc_var})?;
        },
        .Count => {
            out.appendFmt("var {s}: usize = 0; ", .{acc_var})?;
        },
        .Sum => {
            out.appendFmt("var {s}: {s} = 0; ", .{ acc_var, elem_ty_var })?;
        },
        .Min, .Max => {
            out.appendFmt("var {s}: ?{s} = null; ", .{ acc_var, elem_ty_var })?;
        },
        .Find, .ForEach => {},
    }

    // Loop header (forward or reverse).
    if (is_rev) {
        out.appendFmt(
            "var {s}: usize = {s}.len; while ({s} > 0) {{ {s} -= 1; ",
            .{ idx_var, sl_var, idx_var, idx_var },
        )?;
    } else {
        out.appendFmt(
            "var {s}: usize = 0; while ({s} < {s}.len) : ({s} += 1) {{ ",
            .{ idx_var, idx_var, sl_var, idx_var },
        )?;
    }

    // Initial element binding.
    let cur_val_buf = OwnedBytes.init(cg.alloc);
    cur_val_buf.appendFmt("__cp_v0_{d}", .{id})?;
    if (is_mut) {
        out.appendFmt("const {s} = &{s}[{s}]; ", .{ cur_val_buf.asSlice(), sl_var, idx_var })?;
    } else {
        out.appendFmt("const {s} = {s}[{s}]; ", .{ cur_val_buf.asSlice(), sl_var, idx_var })?;
    }

    // Adapter pipeline inside fused loop.
    let ak: usize = 0;
    while (ak < adapters.len) : (ak += 1) {
        let next_val_buf = OwnedBytes.init(cg.alloc);
        next_val_buf.appendFmt("__cp_v{d}_{d}", .{ ak + 1, id })?;
        switch (adapters.items[ak]) {
            .Enumerate => {
                const ev = cg.strSlice(adapter_states.items[ak]);
                out.appendFmt(
                    "const {s} = .{{ .index = {s}, .value = {s} }}; {s} += 1; ",
                    .{ next_val_buf.asSlice(), ev, cur_val_buf.asSlice(), ev },
                )?;
                cur_val_buf.clear();
                cur_val_buf.appendSlice(next_val_buf.asSlice())?;
            },
            .Filter => |pred| {
                let cond = OwnedBytes.init(cg.alloc);
                const one_arg: [1]([]const u8) = [cur_val_buf.asSlice()];
                emitIterFnCall(cg, pred, &one_arg, &cond)?;
                out.appendFmt("if (!({s})) continue; ", .{cond.asSlice()})?;
            },
            .Map => |f_expr| {
                let mapped = OwnedBytes.init(cg.alloc);
                const one_arg: [1]([]const u8) = [cur_val_buf.asSlice()];
                emitIterFnCall(cg, f_expr, &one_arg, &mapped)?;
                out.appendFmt("const {s} = {s}; ", .{ next_val_buf.asSlice(), mapped.asSlice() })?;
                cur_val_buf.clear();
                cur_val_buf.appendSlice(next_val_buf.asSlice())?;
            },
            .Skip => {
                const sv = cg.strSlice(adapter_states.items[ak]);
                out.appendFmt(
                    "if ({s} < __cp_skl_{d}_{d}) {{ {s} += 1; continue; }} ",
                    .{ sv, id, ak, sv },
                )?;
            },
            .Take => {
                const tv = cg.strSlice(adapter_states.items[ak]);
                out.appendFmt(
                    "if ({s} >= __cp_tkl_{d}_{d}) break; {s} += 1; ",
                    .{ tv, id, ak, tv },
                )?;
            },
            .Zip => {
                const zsl = cg.strSlice(adapter_states.items[ak]);
                out.appendFmt(
                    "if (__cp_zi_{d}_{d} >= {s}.len) break; const {s} = .{{ .first = {s}, .second = {s}[__cp_zi_{d}_{d}] }}; __cp_zi_{d}_{d} += 1; ",
                    .{ id, ak, zsl, next_val_buf.asSlice(), cur_val_buf.asSlice(), zsl, id, ak, id, ak },
                )?;
                cur_val_buf.clear();
                cur_val_buf.appendSlice(next_val_buf.asSlice())?;
            },
            .Rev => {},
        }
    }

    const cur_val = cur_val_buf.asSlice();
    // Terminal consumer inside loop.
    switch (terminal) {
        .Fold => |fa| {
            let next_acc = OwnedBytes.init(cg.alloc);
            const two_args: [2]([]const u8) = [ acc_var, cur_val ];
            emitIterFnCall(cg, fa.fn_expr, &two_args, &next_acc)?;
            out.appendFmt("{s} = {s}; ", .{ acc_var, next_acc.asSlice() })?;
        },
        .Any => |pred| {
            let cond = OwnedBytes.init(cg.alloc);
            const one_arg: [1]([]const u8) = [cur_val];
            emitIterFnCall(cg, pred, &one_arg, &cond)?;
            out.appendFmt("if ({s}) {{ {s} = true; break; }} ", .{ cond.asSlice(), acc_var })?;
        },
        .All => |pred| {
            let cond = OwnedBytes.init(cg.alloc);
            const one_arg: [1]([]const u8) = [cur_val];
            emitIterFnCall(cg, pred, &one_arg, &cond)?;
            out.appendFmt("if (!({s})) {{ {s} = false; break; }} ", .{ cond.asSlice(), acc_var })?;
        },
        .Find => |pred| {
            let cond = OwnedBytes.init(cg.alloc);
            const one_arg: [1]([]const u8) = [cur_val];
            emitIterFnCall(cg, pred, &one_arg, &cond)?;
            out.appendFmt(
                "if ({s}) break :{s} @as(?@TypeOf({s}), {s}); ",
                .{ cond.asSlice(), lbl, cur_val, cur_val },
            )?;
        },
        .Position => |pred| {
            let cond = OwnedBytes.init(cg.alloc);
            const one_arg: [1]([]const u8) = [cur_val];
            emitIterFnCall(cg, pred, &one_arg, &cond)?;
            out.appendFmt(
                "if ({s}) break :{s} @as(?usize, {s}); {s} += 1; ",
                .{ cond.asSlice(), lbl, acc_var, acc_var },
            )?;
        },
        .Count => {
            out.appendFmt("_ = {s}; {s} += 1; ", .{ cur_val, acc_var })?;
        },
        .Sum => {
            out.appendFmt("{s} += {s}; ", .{ acc_var, cur_val })?;
        },
        .Min => {
            out.appendFmt(
                "if ({s} == null or {s} < {s}.?) {s} = {s}; ",
                .{ acc_var, cur_val, acc_var, acc_var, cur_val },
            )?;
        },
        .Max => {
            out.appendFmt(
                "if ({s} == null or {s} > {s}.?) {s} = {s}; ",
                .{ acc_var, cur_val, acc_var, acc_var, cur_val },
            )?;
        },
        .ForEach => |f_expr| {
            let step = OwnedBytes.init(cg.alloc);
            const one_arg: [1]([]const u8) = [cur_val];
            emitIterFnCall(cg, f_expr, &one_arg, &step)?;
            out.appendFmt("_ = {s}; ", .{step.asSlice()})?;
        },
    }

    // Loop close + block result.
    out.appendSlice("} ")?;
    switch (terminal) {
        .Find => out.appendFmt("break :{s} null; ", .{lbl})?,
        .Position => out.appendFmt("break :{s} @as(?usize, null); ", .{lbl})?,
        .ForEach => out.appendFmt("break :{s} {{}}; ", .{lbl})?,
        else => out.appendFmt("break :{s} {s}; ", .{ lbl, acc_var })?,
    }
    out.appendSlice("})")?;
    return true;
}
