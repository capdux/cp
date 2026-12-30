// cpc_cp/src/codegen/pattern_emit.cp
// Split companion of `pattern.cp` (keeps both files <= 1,450 LOC).
// 1:1 lossless port of `generate_pattern_match`, `generate_switch_expr_arm_body`,
// and `generate_switch` (type-switch, simple literal/enum Zig `switch`, and
// general pattern-matching `if`-chain with Result/Optional/Enum/Tuple/Object/
// Range/Binding/TypeMatch/Or destructuring & guards).

import std from "std";
import {
    OwnedBytes, ManagedVec, ManagedStringMap, RaiiColError,
} from "cap:col";
import { Span, NO_NODE } from "../span.cp";
import {
    IdRange, MatchExprId, PatternId, TypeId, TypeNode, BorrowTypeNode,
    StmtId, Lit, RangeBound,
} from "../ast.cp";
import { findReferencedVarsInStmt } from "../ast_visitor.cp";
import { Codegen, CgStr } from "./state.cp";
import {
    mapTypeToOwned, errorTypeToCpType,
} from "./types_map.cp";
import { inferCpType } from "./types_infer.cp";
import { emitStmt } from "./stmt.cp";
import { isSelfPtrReceiver, isSelfReceiverIdent } from "./expr/ops.cp";
import { emitExprToOwned, escapeZigStringCompat } from "./expr/mod.cp";
import {
    extractOrEnumCapture, isSimpleLiteralSwitch, collectErrVariantsForType,
    vecContainsStr, checkSwitchExhaustiveness, formatSimpleExpr,
    formatSimplePat, collectPatVariants, patternContainsType,
    formatTypeSwitchCond, isExhaustiveSmallIntOrBool,
    isSwitchArmTailValueExpr, shouldAutoPtrCaptureSelfVariant,
} from "./pattern.cp";

fn isAsciiUpper(b: u8): bool {
    return b >= 'A' && b <= 'Z';
}

fn isAsciiDigit(b: u8): bool {
    return b >= '0' && b <= '9';
}

pub struct BoundPatType {
    pub name: CgStr = CgStr.empty(),
    pub ty: TypeId = NO_NODE,
}

fn appendRangeBoundPlain(cg: *Codegen, rb: RangeBound, out: *OwnedBytes): RaiiColError!void {
    switch (rb) {
        .Int => |v| out.appendFmt("{d}", .{v})?,
        .Ident => |id| out.appendSlice(cg.astIdentText(id))?,
        .NegIdent => |id| out.appendFmt("-{s}", .{cg.astIdentText(id)})?,
    }
}

fn mkReadOnlySliceType(cg: *Codegen, elem: TypeId): RaiiColError!TypeId {
    const arr = cg.pool.pushType(TypeNode{ Array: elem })?;
    return cg.pool.pushType(TypeNode{
        BorrowType: BorrowTypeNode{ inner: arr, is_mut: false, lifetimes: IdRange.empty() },
    });
}

/// 1:1 port of `Codegen::generate_pattern_match`.
pub fn emitPatternMatch(
    cg: *Codegen,
    val_expr: []const u8,
    known_variants: *ManagedVec<CgStr>,
    pat_id: PatternId,
    bound_types: *ManagedVec<BoundPatType>,
    val_cp_ty: TypeId,
    cond_out: *OwnedBytes,
    binds_out: *OwnedBytes,
): RaiiColError!void {
    if (pat_id == NO_NODE) {
        cond_out.appendSlice("true")?;
        return;
    }
    let is_err_val_ty = false;
    if (val_cp_ty != NO_NODE) {
        switch (cg.pool.getType(val_cp_ty)) {
            .Ref => |id| {
                const sym = cg.astIdentText(id);
                is_err_val_ty = std.mem.eql(u8, sym, "Err") || std.mem.eql(u8, sym, "Error");
            },
            else => {},
        }
    }

    switch (cg.pool.getPattern(pat_id)) {
        .Wildcard => cond_out.appendSlice("true")?,
        .Null => cond_out.appendFmt("cp_is_null_val({s})", .{val_expr})?,
        .Lit => |lit| {
            switch (lit) {
                .Int => |v| {
                    if (is_err_val_ty) {
                        cond_out.appendFmt("({s}.code == {d})", .{ val_expr, v })?;
                    } else {
                        cond_out.appendFmt("cp_eq({s}, {d})", .{ val_expr, v })?;
                    }
                },
                .Float => |fv| cond_out.appendFmt("cp_eq({s}, {d})", .{ val_expr, fv })?,
                .Bool => |b| cond_out.appendFmt("cp_eq({s}, {s})", .{ val_expr, if (b) "true" else "false" })?,
                .Str => |sr| {
                    let esc = OwnedBytes.init(cg.alloc);
                    escapeZigStringCompat(cg.astStrText(sr), &esc)?;
                    if (is_err_val_ty) {
                        cond_out.appendFmt("cp_eq({s}.msg, \"{s}\")", .{ val_expr, esc.asSlice() })?;
                    } else {
                        cond_out.appendFmt("cp_eq({s}, \"{s}\")", .{ val_expr, esc.asSlice() })?;
                    }
                },
                else => cond_out.appendSlice("true")?,
            }
        },
        .Range => |rpid| {
            const rp = cg.pool.getRangePattern(rpid);
            let s_buf = OwnedBytes.init(cg.alloc);
            let e_buf = OwnedBytes.init(cg.alloc);
            appendRangeBoundPlain(cg, rp.start, &s_buf)?;
            appendRangeBoundPlain(cg, rp.end, &e_buf)?;
            const cmp_op: []const u8 = if (rp.inclusive) "<=" else "<";
            cond_out.appendFmt("({s} >= {s} and {s} {s} {s})", .{
                val_expr, s_buf.asSlice(), val_expr, cmp_op, e_buf.asSlice(),
            })?;
        },
        .Ident => |id| {
            const sym = cg.astIdentText(id);
            if (std.mem.eql(u8, sym, "_")) {
                cond_out.appendSlice("true")?;
            } else if (vecContainsStr(cg, known_variants, sym)) {
                cond_out.appendFmt("cp_match_tag({s}, .{s})", .{ val_expr, sym })?;
            } else {
                if (val_cp_ty != NO_NODE) {
                    bound_types.push(BoundPatType{ name: cg.internStr(sym)?, ty: val_cp_ty })?;
                }
                let zig_id = cg.bindLocalZigName(sym)?;
                cond_out.appendSlice("true")?;
                binds_out.appendFmt("const {s} = {s}; _ = &{s}; ", .{ zig_id.asSlice(), val_expr, zig_id.asSlice() })?;
                if (val_cp_ty != NO_NODE && switch (cg.pool.getType(val_cp_ty)) { .BoxDyn => true, else => false }) {
                    binds_out.appendFmt("defer {s}.__cp_deinit(); ", .{zig_id.asSlice()})?;
                }
            }
        },
        .Tuple => |pats_range| {
            const pids = cg.pool.getIdSlice(pats_range);
            if (is_err_val_ty && pids.len == 2) {
                let code_e = OwnedBytes.init(cg.alloc);
                code_e.appendFmt("{s}.code", .{val_expr})?;
                let msg_e = OwnedBytes.init(cg.alloc);
                msg_e.appendFmt("{s}.msg", .{val_expr})?;
                const i32_ty = cg.pool.pushType(TypeNode.I32)?;
                const str_ty = cg.pool.pushType(TypeNode.String)?;
                let c0 = OwnedBytes.init(cg.alloc);
                let b0 = OwnedBytes.init(cg.alloc);
                emitPatternMatch(cg, code_e.asSlice(), known_variants, pids[0], bound_types, i32_ty, &c0, &b0)?;
                let c1 = OwnedBytes.init(cg.alloc);
                let b1 = OwnedBytes.init(cg.alloc);
                emitPatternMatch(cg, msg_e.asSlice(), known_variants, pids[1], bound_types, str_ty, &c1, &b1)?;
                binds_out.appendSlice(b0.asSlice())?;
                binds_out.appendSlice(b1.asSlice())?;
                const c0_t = std.mem.eql(u8, c0.asSlice(), "true");
                const c1_t = std.mem.eql(u8, c1.asSlice(), "true");
                if (c0_t && c1_t) {
                    cond_out.appendSlice("true")?;
                } else if (c0_t) {
                    cond_out.appendFmt("({s})", .{c1.asSlice()})?;
                } else if (c1_t) {
                    cond_out.appendFmt("({s})", .{c0.asSlice()})?;
                } else {
                    cond_out.appendFmt("({s} and {s})", .{ c0.asSlice(), c1.asSlice() })?;
                }
                return;
            }
            let rest_pos: usize? = null;
            let ri: usize = 0;
            while (ri < pids.len) : (ri += 1) {
                switch (cg.pool.getPattern(pids[ri])) {
                    .Rest => { rest_pos = ri; break; },
                    else => {},
                }
            }
            let conds = OwnedBytes.init(cg.alloc);
            let idx: usize = 0;
            while (idx < pids.len) : (idx += 1) {
                switch (cg.pool.getPattern(pids[idx])) {
                    .Rest => |inner_p| {
                        if (inner_p != NO_NODE) {
                            switch (cg.pool.getPattern(inner_p)) {
                                .Ident => |id| {
                                    const sym = cg.astIdentText(id);
                                    if (!std.mem.eql(u8, sym, "_")) {
                                        const suffix_len = pids.len - 1 - idx;
                                        let elem_ty: TypeId = NO_NODE;
                                        if (val_cp_ty != NO_NODE) {
                                            switch (cg.pool.getType(val_cp_ty)) {
                                                .BorrowType => |bt| {
                                                    if (!bt.is_mut && bt.inner != NO_NODE) {
                                                        switch (cg.pool.getType(bt.inner)) {
                                                            .Array => |el| { elem_ty = el; },
                                                            else => {},
                                                        }
                                                    }
                                                },
                                                .Array => |el| { elem_ty = el; },
                                                .Tuple => |ts| {
                                                    const tids = cg.pool.getIdSlice(ts);
                                                    if (idx < tids.len) elem_ty = tids[idx]
                                                    else if (tids.len > 0) elem_ty = tids[0]
                                                    else elem_ty = cg.pool.pushType(TypeNode.I32)?;
                                                },
                                                .Object => |fs| {
                                                    const fids = cg.pool.getIdSlice(fs);
                                                    if (idx < fids.len) elem_ty = cg.pool.getField(fids[idx]).ty
                                                    else if (fids.len > 0) elem_ty = cg.pool.getField(fids[0]).ty
                                                    else elem_ty = cg.pool.pushType(TypeNode.I32)?;
                                                },
                                                else => {},
                                            }
                                        }
                                        if (elem_ty != NO_NODE) {
                                            bound_types.push(BoundPatType{
                                                name: cg.internStr(sym)?,
                                                ty: mkReadOnlySliceType(cg, elem_ty)?,
                                            })?;
                                        }
                                        let zig_id = cg.bindLocalZigName(sym)?;
                                        binds_out.appendFmt(
                                            "const {s} = cp_unpack_slice({s}, {d}, {d}); _ = &{s}; ",
                                            .{ zig_id.asSlice(), val_expr, idx, suffix_len, zig_id.asSlice() },
                                        )?;
                                    }
                                },
                                else => {},
                            }
                        }
                        continue;
                    },
                    else => {},
                }
                let elem_expr = OwnedBytes.init(cg.alloc);
                if (r_idx := rest_pos) {
                    if (idx > r_idx) {
                        elem_expr.appendFmt("cp_unpack_tail({s}, {d})", .{ val_expr, pids.len - idx })?;
                    } else {
                        elem_expr.appendFmt("cp_unpack_elem({s}, {d})", .{ val_expr, idx })?;
                    }
                } else {
                    elem_expr.appendFmt("cp_unpack_elem({s}, {d})", .{ val_expr, idx })?;
                }
                let sub_ty: TypeId = NO_NODE;
                if (val_cp_ty != NO_NODE) {
                    switch (cg.pool.getType(val_cp_ty)) {
                        .Tuple => |ts| {
                            const tids = cg.pool.getIdSlice(ts);
                            if (r_idx := rest_pos) {
                                if (idx > r_idx) {
                                    const off = pids.len - idx;
                                    if (tids.len >= off) sub_ty = tids[tids.len - off];
                                } else if (idx < tids.len) {
                                    sub_ty = tids[idx];
                                }
                            } else if (idx < tids.len) {
                                sub_ty = tids[idx];
                            }
                        },
                        .Object => |fs| {
                            const fids = cg.pool.getIdSlice(fs);
                            if (r_idx := rest_pos) {
                                if (idx > r_idx) {
                                    const off = pids.len - idx;
                                    if (fids.len >= off) sub_ty = cg.pool.getField(fids[fids.len - off]).ty;
                                } else if (idx < fids.len) {
                                    sub_ty = cg.pool.getField(fids[idx]).ty;
                                }
                            } else if (idx < fids.len) {
                                sub_ty = cg.pool.getField(fids[idx]).ty;
                            }
                        },
                        .Array => |el| { sub_ty = el; },
                        else => {},
                    }
                }
                let sc = OwnedBytes.init(cg.alloc);
                let sb = OwnedBytes.init(cg.alloc);
                emitPatternMatch(cg, elem_expr.asSlice(), known_variants, pids[idx], bound_types, sub_ty, &sc, &sb)?;
                if (!std.mem.eql(u8, sc.asSlice(), "true")) {
                    if (!conds.isEmpty()) conds.appendSlice(" and ")?;
                    conds.appendSlice(sc.asSlice())?;
                }
                binds_out.appendSlice(sb.asSlice())?;
            }
            if (conds.isEmpty()) {
                cond_out.appendSlice("true")?;
            } else {
                cond_out.appendFmt("({s})", .{conds.asSlice()})?;
            }
        },
        .Object => |props_range| {
            const pids = cg.pool.getIdSlice(props_range);
            let non_rest = ManagedStringMap<u8>.init(cg.alloc);
            let ni: usize = 0;
            while (ni < pids.len) : (ni += 1) {
                const p = cg.pool.getObjectPatProp(pids[ni]);
                if (!p.is_rest) non_rest.put(cg.astIdentText(p.key), 1)?;
            }
            let conds = OwnedBytes.init(cg.alloc);
            let i: usize = 0;
            while (i < pids.len) : (i += 1) {
                const prop = cg.pool.getObjectPatProp(pids[i]);
                const ksym = cg.astIdentText(prop.key);
                if (prop.is_rest) {
                    const is_wc = prop.val != NO_NODE && switch (cg.pool.getPattern(prop.val)) { .Wildcard => true, else => false };
                    if (std.mem.eql(u8, ksym, "*") || std.mem.eql(u8, ksym, "_") || is_wc) continue;
                    let rem_ids = ManagedVec<u32>.init(cg.alloc);
                    let inits = OwnedBytes.init(cg.alloc);
                    if (val_cp_ty != NO_NODE) {
                        switch (cg.pool.getType(val_cp_ty)) {
                            .Object => |fs| {
                                const fids = cg.pool.getIdSlice(fs);
                                let fi: usize = 0;
                                while (fi < fids.len) : (fi += 1) {
                                    const f = cg.pool.getField(fids[fi]);
                                    const fnm = cg.astIdentText(f.ident);
                                    if (!non_rest.contains(fnm)) {
                                        rem_ids.push(fids[fi])?;
                                        if (!inits.isEmpty()) inits.appendSlice(", ")?;
                                        inits.appendFmt(".{s} = {s}.{s}", .{ fnm, val_expr, fnm })?;
                                    }
                                }
                            },
                            else => {},
                        }
                    }
                    const rest_ty = cg.pool.pushType(TypeNode{ Object: cg.pool.pushIdList(rem_ids.asSlice())? })?;
                    bound_types.push(BoundPatType{ name: cg.internStr(ksym)?, ty: rest_ty })?;
                    if (inits.isEmpty()) {
                        binds_out.appendFmt("const {s} = .{{}}; _ = &{s}; ", .{ ksym, ksym })?;
                    } else {
                        binds_out.appendFmt("const {s} = .{{ {s} }}; _ = &{s}; ", .{ ksym, inits.asSlice(), ksym })?;
                    }
                    continue;
                }
                let field_expr = OwnedBytes.init(cg.alloc);
                field_expr.appendFmt("{s}.{s}", .{ val_expr, ksym })?;
                if (prop.val != NO_NODE) {
                    let sc = OwnedBytes.init(cg.alloc);
                    let sb = OwnedBytes.init(cg.alloc);
                    emitPatternMatch(cg, field_expr.asSlice(), known_variants, prop.val, bound_types, NO_NODE, &sc, &sb)?;
                    if (!std.mem.eql(u8, sc.asSlice(), "true")) {
                        if (!conds.isEmpty()) conds.appendSlice(" and ")?;
                        conds.appendSlice(sc.asSlice())?;
                    }
                    binds_out.appendSlice(sb.asSlice())?;
                } else if (!std.mem.eql(u8, ksym, "_")) {
                    binds_out.appendFmt("const {s} = {s}; _ = &{s}; ", .{ ksym, field_expr.asSlice(), ksym })?;
                }
            }
            if (conds.isEmpty()) cond_out.appendSlice("true")? else cond_out.appendFmt("({s})", .{conds.asSlice()})?;
        },
        .Enum => |epid| {
            const ep = cg.pool.getEnumPattern(epid);
            const ename = cg.astIdentText(ep.enum_name);
            const vname = cg.astIdentText(ep.variant_name);
            let base_cond = OwnedBytes.init(cg.alloc);
            base_cond.appendFmt("cp_match_tag({s}, .{s})", .{ val_expr, vname })?;

            if (tp := ep.tuple_pats) {
                const tids = cg.pool.getIdSlice(tp);
                let payload_expr = OwnedBytes.init(cg.alloc);
                payload_expr.appendFmt("@field({s}, \"{s}\")", .{ val_expr, vname })?;
                if (tids.len == 1) {
                    let sub_ty: TypeId = NO_NODE;
                    if (ename.len > 0) {
                        if (eid := cg.enum_defs.get(ename)) {
                            const vids = cg.pool.getIdSlice(cg.pool.getEnum(eid).variants);
                            let vi: usize = 0;
                            while (vi < vids.len) : (vi += 1) {
                                const v = cg.pool.getEnumVariant(vids[vi]);
                                if (std.mem.eql(u8, cg.astIdentText(v.ident), vname)) {
                                    sub_ty = v.tuple_type;
                                    break;
                                }
                            }
                        }
                    }
                    let sc = OwnedBytes.init(cg.alloc);
                    emitPatternMatch(cg, payload_expr.asSlice(), known_variants, tids[0], bound_types, sub_ty, &sc, binds_out)?;
                    if (std.mem.eql(u8, sc.asSlice(), "true")) {
                        cond_out.appendSlice(base_cond.asSlice())?;
                    } else {
                        cond_out.appendFmt("({s} and {s})", .{ base_cond.asSlice(), sc.asSlice() })?;
                    }
                    return;
                }
                let conds = OwnedBytes.fromSlice(cg.alloc, base_cond.asSlice())?;
                let i: usize = 0;
                while (i < tids.len) : (i += 1) {
                    let elem_e = OwnedBytes.init(cg.alloc);
                    elem_e.appendFmt("cp_unpack_elem({s}, {d})", .{ payload_expr.asSlice(), i })?;
                    let sc = OwnedBytes.init(cg.alloc);
                    emitPatternMatch(cg, elem_e.asSlice(), known_variants, tids[i], bound_types, NO_NODE, &sc, binds_out)?;
                    if (!std.mem.eql(u8, sc.asSlice(), "true")) {
                        conds.appendFmt(" and {s}", .{sc.asSlice()})?;
                    }
                }
                cond_out.appendFmt("({s})", .{conds.asSlice()})?;
                return;
            }
            if (fr := ep.fields) {
                const is_struct_pat = vname.len == 0;
                let payload_expr = OwnedBytes.init(cg.alloc);
                if (is_struct_pat) {
                    payload_expr.appendSlice(val_expr)?;
                } else {
                    payload_expr.appendFmt("@field({s}, \"{s}\")", .{ val_expr, vname })?;
                }
                let conds = OwnedBytes.init(cg.alloc);
                if (!is_struct_pat) conds.appendSlice(base_cond.asSlice())?;
                let is_tuple_var = false;
                if (ename.len > 0) {
                    if (eid := cg.enum_defs.get(ename)) {
                        const vids = cg.pool.getIdSlice(cg.pool.getEnum(eid).variants);
                        let vi: usize = 0;
                        while (vi < vids.len) : (vi += 1) {
                            const v = cg.pool.getEnumVariant(vids[vi]);
                            if (std.mem.eql(u8, cg.astIdentText(v.ident), vname) && v.tuple_type != NO_NODE) {
                                is_tuple_var = true;
                                break;
                            }
                        }
                    }
                }
                const fids = cg.pool.getIdSlice(fr);
                let i: usize = 0;
                while (i < fids.len) : (i += 1) {
                    const f = cg.pool.getObjectPatProp(fids[i]);
                    const fnm = cg.astIdentText(f.key);
                    if (f.is_rest) {
                        if (!std.mem.eql(u8, fnm, "_") && !std.mem.eql(u8, fnm, "*")) {
                            binds_out.appendFmt("const {s} = {s}; _ = &{s}; ", .{ fnm, payload_expr.asSlice(), fnm })?;
                        }
                        continue;
                    }
                    let f_expr = OwnedBytes.init(cg.alloc);
                    if (is_tuple_var) {
                        f_expr.appendSlice(payload_expr.asSlice())?;
                    } else {
                        f_expr.appendFmt("{s}.{s}", .{ payload_expr.asSlice(), fnm })?;
                    }
                    if (f.val != NO_NODE) {
                        let sc = OwnedBytes.init(cg.alloc);
                        emitPatternMatch(cg, f_expr.asSlice(), known_variants, f.val, bound_types, NO_NODE, &sc, binds_out)?;
                        if (!std.mem.eql(u8, sc.asSlice(), "true")) {
                            if (!conds.isEmpty()) conds.appendSlice(" and ")?;
                            conds.appendSlice(sc.asSlice())?;
                        }
                    } else if (!std.mem.eql(u8, fnm, "_")) {
                        binds_out.appendFmt("const {s} = {s}; _ = &{s}; ", .{ fnm, f_expr.asSlice(), fnm })?;
                    }
                }
                if (conds.isEmpty()) cond_out.appendSlice("true")? else cond_out.appendFmt("({s})", .{conds.asSlice()})?;
                return;
            }
            cond_out.appendSlice(base_cond.asSlice())?;
        },
        .Binding => |bp| {
            const bsym = cg.astIdentText(bp.ident);
            if (bp.subpat != NO_NODE) {
                switch (cg.pool.getPattern(bp.subpat)) {
                    .Ident => |tid| {
                        const tsym = cg.astIdentText(tid);
                        if (cg.class_defs.contains(tsym) || cg.trait_defs.contains(tsym) || (tsym.len > 0 && isAsciiUpper(tsym[0]))) {
                            if (is_err_val_ty) {
                                cond_out.appendFmt("({s}.downcast({s}) != null)", .{ val_expr, tsym })?;
                                if (!std.mem.eql(u8, bsym, "_")) {
                                    binds_out.appendFmt("const {s}: *const {s} = {s}.downcast({s}).?; _ = &{s}; ", .{ bsym, tsym, val_expr, tsym, bsym })?;
                                }
                                return;
                            }
                            cond_out.appendFmt("({s}.vtable.__type_id == {s}.__TYPE_ID)", .{ val_expr, tsym })?;
                            if (!std.mem.eql(u8, bsym, "_")) {
                                binds_out.appendFmt("const {s}: *{s} = @ptrCast(@alignCast({s}.ptr)); _ = &{s}; ", .{ bsym, tsym, val_expr, bsym })?;
                            }
                            return;
                        }
                    },
                    else => {},
                }
            }
            let sub_b = OwnedBytes.init(cg.alloc);
            emitPatternMatch(cg, val_expr, known_variants, bp.subpat, bound_types, val_cp_ty, cond_out, &sub_b)?;
            if (!std.mem.eql(u8, bsym, "_")) {
                if (val_cp_ty != NO_NODE) {
                    bound_types.push(BoundPatType{ name: cg.internStr(bsym)?, ty: val_cp_ty })?;
                }
                binds_out.appendFmt("const {s} = {s}; _ = &{s}; ", .{ bsym, val_expr, bsym })?;
            }
            binds_out.appendSlice(sub_b.asSlice())?;
        },
        .TypeMatch => |tm| {
            const sym = cg.astIdentText(tm.ident);
            const is_disc = std.mem.eql(u8, sym, "_");
            if (!is_disc && tm.ty != NO_NODE) {
                bound_types.push(BoundPatType{ name: cg.internStr(sym)?, ty: tm.ty })?;
            }
            if (tm.ty != NO_NODE) {
                switch (cg.pool.getType(tm.ty)) {
                    .String => {
                        cond_out.appendFmt("(std.meta.activeTag({s}) == .string)", .{val_expr})?;
                        if (!is_disc) binds_out.appendFmt("const {s} = {s}.string; _ = &{s}; ", .{ sym, val_expr, sym })?;
                        return;
                    },
                    .I32 => {
                        cond_out.appendFmt("(std.meta.activeTag({s}) == .int)", .{val_expr})?;
                        if (!is_disc) binds_out.appendFmt("const {s} = {s}.int; _ = &{s}; ", .{ sym, val_expr, sym })?;
                        return;
                    },
                    .F32, .F64 => {
                        cond_out.appendFmt("(std.meta.activeTag({s}) == .float)", .{val_expr})?;
                        if (!is_disc) binds_out.appendFmt("const {s} = {s}.float; _ = &{s}; ", .{ sym, val_expr, sym })?;
                        return;
                    },
                    .Bool => {
                        cond_out.appendFmt("(std.meta.activeTag({s}) == .boolean)", .{val_expr})?;
                        if (!is_disc) binds_out.appendFmt("const {s} = {s}.boolean; _ = &{s}; ", .{ sym, val_expr, sym })?;
                        return;
                    },
                    .Ref => |rid| {
                        const rsym = cg.astIdentText(rid);
                        if (is_err_val_ty) {
                            cond_out.appendFmt("({s}.downcast({s}) != null)", .{ val_expr, rsym })?;
                            if (!is_disc) binds_out.appendFmt("const {s}: *const {s} = {s}.downcast({s}).?; _ = &{s}; ", .{ sym, rsym, val_expr, rsym, sym })?;
                            return;
                        }
                        cond_out.appendFmt("({s}.vtable.__type_id == {s}.__TYPE_ID)", .{ val_expr, rsym })?;
                        if (!is_disc) binds_out.appendFmt("const {s}: *{s} = @ptrCast(@alignCast({s}.ptr)); _ = &{s}; ", .{ sym, rsym, val_expr, sym })?;
                        return;
                    },
                    else => {},
                }
            }
            cond_out.appendSlice("true")?;
            if (!is_disc) binds_out.appendFmt("const {s} = {s}; _ = &{s}; ", .{ sym, val_expr, sym })?;
        },
        .Or => |or_range| {
            const pids = cg.pool.getIdSlice(or_range);
            cond_out.appendByte('(')?;
            let i: usize = 0;
            while (i < pids.len) : (i += 1) {
                if (i > 0) cond_out.appendSlice(" or ")?;
                let dummy_b = OwnedBytes.init(cg.alloc);
                emitPatternMatch(cg, val_expr, known_variants, pids[i], bound_types, val_cp_ty, cond_out, &dummy_b)?;
            }
            cond_out.appendByte(')')?;
            const cap_res = extractOrEnumCapture(cg, pids);
            if (cap_res.is_valid) {
                if (cap := cap_res.cap) {
                    const csym = cg.astIdentText(cap);
                    if (!std.mem.eql(u8, csym, "_")) {
                        let arms = OwnedBytes.init(cg.alloc);
                        let k: usize = 0;
                        while (k < pids.len) : (k += 1) {
                            switch (cg.pool.getPattern(pids[k])) {
                                .Enum => |epid| {
                                    const ep = cg.pool.getEnumPattern(epid);
                                    const en = cg.astIdentText(ep.enum_name);
                                    const vn = cg.astIdentText(ep.variant_name);
                                    if (!arms.isEmpty()) arms.appendSlice(", ")?;
                                    if (en.len == 0) {
                                        arms.appendFmt(".{s} => |__cp_or_p| __cp_or_p", .{vn})?;
                                    } else {
                                        arms.appendFmt("{s}.{s} => |__cp_or_p| __cp_or_p", .{ en, vn })?;
                                    }
                                },
                                else => {},
                            }
                        }
                        if (!arms.isEmpty()) {
                            binds_out.appendFmt(
                                "const {s} = switch ({s}) {{ {s}, else => unreachable }}; _ = &{s}; ",
                                .{ csym, val_expr, arms.asSlice(), csym },
                            )?;
                        }
                    }
                }
            }
        },
        .Type => |ty| {
            let m = mapTypeToOwned(cg, ty)?;
            cond_out.appendFmt("({s} == {s})", .{ val_expr, m.asSlice() })?;
        },
        .Expr => |eid| {
            let ec = OwnedBytes.init(cg.alloc);
            formatSimpleExpr(cg, eid, &ec)?;
            cond_out.appendFmt("cp_eq({s}, {s})", .{ val_expr, ec.asSlice() })?;
        },
        else => cond_out.appendSlice("true")?,
    }
}

pub fn emitSwitchExprArmBody(cg: *Codegen, body: StmtId, out: *OwnedBytes): RaiiColError!void {
    if (body == NO_NODE) {
        out.appendSlice("{}")?;
        return;
    }
    switch (cg.pool.getStmt(body)) {
        .Expr => |e| {
            let ec = emitExprToOwned(cg, e)?;
            out.appendSlice(ec.asSlice())?;
        },
        .Block => |b| emitSwitchExprBlockBody(cg, b.body, out)?,
        .UnsafeBlock => |b| emitSwitchExprBlockBody(cg, b.body, out)?,
        else => {
            const case_start = cg.current_case_content.content.len;
            const case_nl = cg.current_case_content.newline_count;
            emitStmt(cg, body)?;
            const s_str = std.mem.trim(u8, cg.current_case_content.asSlice()[case_start..], " \t\r\n");
            out.appendFmt("{{\n{s}\n}}", .{s_str})?;
            cg.current_case_content.content.truncate(case_start);
            cg.current_case_content.newline_count = case_nl;
        },
    }
}

fn emitSwitchExprBlockBody(cg: *Codegen, body_range: IdRange, out: *OwnedBytes): RaiiColError!void {
    const sids = cg.pool.getIdSlice(body_range);
    if (sids.len == 1) {
        switch (cg.pool.getStmt(sids[0])) {
            .Expr => |e| {
                if (isSwitchArmTailValueExpr(cg, e)) {
                    let ec = emitExprToOwned(cg, e)?;
                    out.appendSlice(ec.asSlice())?;
                    return;
                }
            },
            else => {},
        }
    }
    const has_tail_val = sids.len > 0 && switch (cg.pool.getStmt(sids[sids.len - 1])) {
        .Expr => |e| isSwitchArmTailValueExpr(cg, e),
        else => false,
    };
    if (!cg.is_state_machine) cg.pushScope()?;
    const case_start = cg.current_case_content.content.len;
    const case_nl = cg.current_case_content.newline_count;

    if (has_tail_val) {
        const blk_id = cg.nextTmp();
        let blk_lbl = OwnedBytes.init(cg.alloc);
        blk_lbl.appendFmt("blk_sw_arm_{d}", .{blk_id})?;
        let idx: usize = 0;
        while (idx < sids.len) : (idx += 1) {
            if (idx + 1 == sids.len) {
                switch (cg.pool.getStmt(sids[idx])) {
                    .Expr => |tail_e| {
                        let ec = emitExprToOwned(cg, tail_e)?;
                        let brk = OwnedBytes.init(cg.alloc);
                        brk.appendFmt("break :{s} {s};", .{ blk_lbl.asSlice(), ec.asSlice() })?;
                        cg.writeToCase(brk.asSlice())?;
                    },
                    else => {},
                }
            } else {
                emitStmt(cg, sids[idx])?;
            }
        }
        const s_str = std.mem.trim(u8, cg.current_case_content.asSlice()[case_start..], " \t\r\n");
        out.appendFmt("{s}: {{\n{s}\n}}", .{ blk_lbl.asSlice(), s_str })?;
    } else {
        let idx: usize = 0;
        while (idx < sids.len) : (idx += 1) {
            emitStmt(cg, sids[idx])?;
        }
        const s_str = std.mem.trim(u8, cg.current_case_content.asSlice()[case_start..], " \t\r\n");
        out.appendFmt("{{\n{s}\n}}", .{s_str})?;
    }

    cg.current_case_content.content.truncate(case_start);
    cg.current_case_content.newline_count = case_nl;
    if (!cg.is_state_machine) cg.popScope();
}

fn emitStmtArmBody(cg: *Codegen, body: StmtId, out: *OwnedBytes): RaiiColError!void {
    const case_start = cg.current_case_content.content.len;
    const case_nl = cg.current_case_content.newline_count;
    if (body != NO_NODE) {
        switch (cg.pool.getStmt(body)) {
            .Block => |b| {
                const sids = cg.pool.getIdSlice(b.body);
                let i: usize = 0;
                while (i < sids.len) : (i += 1) emitStmt(cg, sids[i])?;
            },
            else => emitStmt(cg, body)?,
        }
    }
    const s_str = std.mem.trim(u8, cg.current_case_content.asSlice()[case_start..], " \t\r\n");
    out.appendFmt("{{\n{s}\n}}", .{s_str})?;
    cg.current_case_content.content.truncate(case_start);
    cg.current_case_content.newline_count = case_nl;
}

/// 1:1 port of `Codegen::generate_switch`.
pub fn emitSwitchImpl(
    cg: *Codegen,
    match_id: MatchExprId,
    is_expr: bool,
    out: *OwnedBytes,
): RaiiColError!void {
    const m = cg.pool.getMatchExpr(match_id);
    const aids = cg.pool.getIdSlice(m.arms);
    const disc_cp_ty = inferCpType(cg, m.disc)?;
    checkSwitchExhaustiveness(cg, match_id, disc_cp_ty)?;

    let is_pure_error_disc = false;
    if (disc_cp_ty != NO_NODE) {
        switch (cg.pool.getType(disc_cp_ty)) {
            .Ref => |id| {
                const sym = cg.astIdentText(id);
                is_pure_error_disc = std.mem.eql(u8, sym, "anyerror") || cg.error_sets.contains(sym);
            },
            else => {},
        }
    }

    let is_result_disc = false;
    if (!is_pure_error_disc) {
        if (disc_cp_ty != NO_NODE) {
            switch (cg.pool.getType(disc_cp_ty)) {
                .ResultType, .ErrorUnion => { is_result_disc = true; },
                else => {},
            }
        }
        if (!is_result_disc) {
            let i: usize = 0;
            while (i < aids.len) : (i += 1) {
                const p = cg.pool.getMatchArm(aids[i]).pat;
                if (p != NO_NODE) {
                    switch (cg.pool.getPattern(p)) {
                        .Err => { is_result_disc = true; break; },
                        .Enum => |epid| {
                            const en = cg.astIdentText(cg.pool.getEnumPattern(epid).enum_name);
                            if (std.mem.eql(u8, en, "err") || std.mem.eql(u8, en, "error") || cg.error_sets.contains(en)) {
                                is_result_disc = true;
                                break;
                            }
                        },
                        else => {},
                    }
                }
            }
        }
    }

    // 1. Type switch (`comptime` type matching lowered to `if (T == ...)`)
    let is_type_switch = disc_cp_ty != NO_NODE && switch (cg.pool.getType(disc_cp_ty)) {
        .Ref => |id| std.mem.eql(u8, cg.astIdentText(id), "type"),
        else => false,
    };
    if (!is_type_switch) {
        let i: usize = 0;
        while (i < aids.len) : (i += 1) {
            if (patternContainsType(cg, cg.pool.getMatchArm(aids[i]).pat)) {
                is_type_switch = true;
                break;
            }
        }
    }
    if (is_type_switch && isSimpleLiteralSwitch(cg, match_id)) {
        emitTypeSwitch(cg, m.disc, aids, is_expr, out)?;
        return;
    }

    // 2. Simple literal / enum Zig `switch`
    if (!is_result_disc && isSimpleLiteralSwitch(cg, match_id)) {
        emitSimpleLiteralSwitch(cg, match_id, m.disc, aids, disc_cp_ty, is_pure_error_disc, is_expr, out)?;
        return;
    }

    // 3. General pattern matching (`if`-chain inside labeled block)
    emitGeneralSwitch(cg, m.disc, aids, disc_cp_ty, is_result_disc, is_expr, out)?;
}

fn emitTypeSwitch(
    cg: *Codegen,
    disc: u32,
    aids: []const u32,
    is_expr: bool,
    out: *OwnedBytes,
): RaiiColError!void {
    let disc_code = emitExprToOwned(cg, disc)?;
    let buf = OwnedBytes.init(cg.alloc);
    let has_else = false;
    let idx: usize = 0;
    while (idx < aids.len) : (idx += 1) {
        const arm = cg.pool.getMatchArm(aids[idx]);
        let cond = OwnedBytes.init(cg.alloc);
        const has_cond = formatTypeSwitchCond(cg, arm.pat, disc_code.asSlice(), &cond)?;
        let body_str = OwnedBytes.init(cg.alloc);
        if (is_expr) {
            emitSwitchExprArmBody(cg, arm.body, &body_str)?;
        } else {
            emitStmtArmBody(cg, arm.body, &body_str)?;
        }
        if (has_cond) {
            if (idx == 0) {
                buf.appendFmt("if {s} {s}", .{ cond.asSlice(), body_str.asSlice() })?;
            } else {
                buf.appendFmt(" else if {s} {s}", .{ cond.asSlice(), body_str.asSlice() })?;
            }
        } else {
            has_else = true;
            if (idx == 0) {
                buf.appendSlice(body_str.asSlice())?;
            } else {
                buf.appendFmt(" else {s}", .{body_str.asSlice()})?;
            }
        }
    }
    if (!has_else && is_expr) {
        buf.appendSlice(" else unreachable")?;
    }
    if (is_expr) {
        out.appendFmt("({s})", .{buf.asSlice()})?;
    } else {
        out.appendSlice(buf.asSlice())?;
    }
}

fn isAllCapsConst(sym: []const u8): bool {
    let has_upper = false;
    let i: usize = 0;
    while (i < sym.len) : (i += 1) {
        const c = sym[i];
        if (isAsciiUpper(c)) {
            has_upper = true;
        } else if (!isAsciiDigit(c) && c != '_') {
            return false;
        }
    }
    return has_upper;
}

fn emitSimpleLiteralSwitch(
    cg: *Codegen,
    match_id: MatchExprId,
    disc: u32,
    aids: []const u32,
    disc_cp_ty: TypeId,
    is_pure_error_disc: bool,
    is_expr: bool,
    out: *OwnedBytes,
): RaiiColError!void {
    const is_self_ptr = isSelfPtrReceiver(cg) && isSelfReceiverIdent(cg, disc);
    let disc_code = emitExprToOwned(cg, disc)?;
    if (is_self_ptr) disc_code.appendSlice(".*")?;

    let is_exhaustive_enum = false;
    if (disc_cp_ty != NO_NODE) {
        switch (cg.pool.getType(disc_cp_ty)) {
            .Ref => |id| {
                const sym = cg.astIdentText(id);
                if (eid := cg.enum_defs.get(sym)) {
                    const vids = cg.pool.getIdSlice(cg.pool.getEnum(eid).variants);
                    let is_pure = vids.len > 0;
                    let vi: usize = 0;
                    while (vi < vids.len) : (vi += 1) {
                        const v = cg.pool.getEnumVariant(vids[vi]);
                        if (v.fields != null || v.from_err != null) { is_pure = false; break; }
                    }
                    if (is_pure) {
                        let covered = ManagedStringMap<u8>.init(cg.alloc);
                        let i: usize = 0;
                        while (i < aids.len) : (i += 1) {
                            const arm = cg.pool.getMatchArm(aids[i]);
                            if (arm.guard == NO_NODE) collectPatVariants(cg, arm.pat, &covered)?;
                        }
                        let all_cov = true;
                        let vj: usize = 0;
                        while (vj < vids.len) : (vj += 1) {
                            if (!covered.contains(cg.astIdentText(cg.pool.getEnumVariant(vids[vj]).ident))) {
                                all_cov = false;
                                break;
                            }
                        }
                        is_exhaustive_enum = all_cov;
                    }
                } else if (esid := cg.error_sets.get(sym)) {
                    const vids = cg.pool.getIdSlice(cg.pool.getErrorSet(esid).variants);
                    if (vids.len > 0 && !cg.open_error_sets.contains(sym)) {
                        let covered = ManagedStringMap<u8>.init(cg.alloc);
                        let i: usize = 0;
                        while (i < aids.len) : (i += 1) {
                            const arm = cg.pool.getMatchArm(aids[i]);
                            if (arm.guard == NO_NODE) collectPatVariants(cg, arm.pat, &covered)?;
                        }
                        let all_cov = true;
                        let vj: usize = 0;
                        while (vj < vids.len) : (vj += 1) {
                            if (!covered.contains(cg.astIdentText(cg.pool.getIdent(vids[vj])))) {
                                all_cov = false;
                                break;
                            }
                        }
                        is_exhaustive_enum = all_cov;
                    }
                }
            },
            else => {},
        }
    }
    const is_exhaustive_small = isExhaustiveSmallIntOrBool(cg, match_id, disc_cp_ty);

    let arms_code = OwnedBytes.init(cg.alloc);
    let has_else = false;
    let ai: usize = 0;
    while (ai < aids.len) : (ai += 1) {
        const arm = cg.pool.getMatchArm(aids[ai]);
        let is_wc_arm = false;
        if (arm.pat != NO_NODE) {
            switch (cg.pool.getPattern(arm.pat)) {
                .Wildcard => { is_wc_arm = true; },
                .Ident => |id| {
                    const sym = cg.astIdentText(id);
                    is_wc_arm = std.mem.eql(u8, sym, "_") || std.mem.eql(u8, sym, "else");
                },
                else => {},
            }
        }
        if ((is_exhaustive_enum || is_exhaustive_small) && is_wc_arm) continue;

        cg.pushScope()?;
        let bound_ident: []const u8 = "";
        let pat_arm = OwnedBytes.init(cg.alloc);
        const inline_prefix: []const u8 = if (arm.is_inline) "inline " else "";

        switch (cg.pool.getPattern(arm.pat)) {
            .Enum => |epid| {
                const ep = cg.pool.getEnumPattern(epid);
                const en = cg.astIdentText(ep.enum_name);
                const vn = cg.astIdentText(ep.variant_name);
                let base = OwnedBytes.init(cg.alloc);
                if (en.len == 0) {
                    base.appendFmt(".{s}", .{vn})?;
                } else if (std.mem.eql(u8, en, "err") || std.mem.eql(u8, en, "error")) {
                    base.appendFmt("error.{s}", .{vn})?;
                } else {
                    base.appendFmt("{s}.{s}", .{ en, vn })?;
                }
                if (tp := ep.tuple_pats) {
                    const tids = cg.pool.getIdSlice(tp);
                    if (tids.len == 1) {
                        switch (cg.pool.getPattern(tids[0])) {
                            .Ident => |id| {
                                const csym = cg.astIdentText(id);
                                if (std.mem.eql(u8, csym, "_")) {
                                    pat_arm.appendFmt("{s}{s} =>", .{ inline_prefix, base.asSlice() })?;
                                } else {
                                    bound_ident = csym;
                                    let zcap = cg.bindLocalZigName(csym)?;
                                    const auto_p = is_self_ptr && shouldAutoPtrCaptureSelfVariant(cg, vn, csym, arm.body);
                                    const pp: []const u8 = if (auto_p) "*" else "";
                                    pat_arm.appendFmt("{s}{s} => |{s}{s}|", .{ inline_prefix, base.asSlice(), pp, zcap.asSlice() })?;
                                }
                            },
                            else => pat_arm.appendFmt("{s}{s} =>", .{ inline_prefix, base.asSlice() })?,
                        }
                    } else {
                        pat_arm.appendFmt("{s}{s} =>", .{ inline_prefix, base.asSlice() })?;
                    }
                } else if (cap := arm.capture) {
                    const csym = cg.astIdentText(cap);
                    if (std.mem.eql(u8, csym, "_")) {
                        pat_arm.appendFmt("{s}{s} =>", .{ inline_prefix, base.asSlice() })?;
                    } else {
                        bound_ident = csym;
                        let zcap = cg.bindLocalZigName(csym)?;
                        const auto_p = !arm.is_capture_ptr && is_self_ptr && shouldAutoPtrCaptureSelfVariant(cg, vn, csym, arm.body);
                        const pp: []const u8 = if (arm.is_capture_ptr || auto_p) "*" else "";
                        pat_arm.appendFmt("{s}{s} => |{s}{s}|", .{ inline_prefix, base.asSlice(), pp, zcap.asSlice() })?;
                    }
                } else {
                    pat_arm.appendFmt("{s}{s} =>", .{ inline_prefix, base.asSlice() })?;
                }
            },
            .Ident => |id| {
                const sym = cg.astIdentText(id);
                if (std.mem.eql(u8, sym, "_") || std.mem.eql(u8, sym, "else")) {
                    has_else = true;
                    pat_arm.appendFmt("{s}else =>", .{inline_prefix})?;
                } else {
                    const is_const_m = cg.const_vars.contains(sym) || cg.locals.contains(sym) || isAllCapsConst(sym);
                    if (is_const_m) {
                        let rz = cg.resolveLocalZigName(sym)?;
                        pat_arm.appendFmt("{s}{s} =>", .{ inline_prefix, rz.asSlice() })?;
                    } else {
                        has_else = true;
                        let bvars = ManagedStringMap<bool>.init(cg.alloc);
                        findReferencedVarsInStmt(cg.pool, cg.source, arm.body, &bvars)?;
                        if (bvars.contains(sym)) {
                            bound_ident = sym;
                            let zcap = cg.bindLocalZigName(sym)?;
                            pat_arm.appendFmt("else => |{s}|", .{zcap.asSlice()})?;
                        } else {
                            pat_arm.appendSlice("else =>")?;
                        }
                    }
                }
            },
            else => {
                let s = OwnedBytes.init(cg.alloc);
                formatSimplePat(cg, arm.pat, &has_else, &s)?;
                let eff_cap = arm.capture;
                if (eff_cap == null) {
                    switch (cg.pool.getPattern(arm.pat)) {
                        .Or => |or_range| {
                            const ores = extractOrEnumCapture(cg, cg.pool.getIdSlice(or_range));
                            if (ores.is_valid) eff_cap = ores.cap;
                        },
                        else => {},
                    }
                }
                pat_arm.appendFmt("{s}{s} =>", .{ inline_prefix, s.asSlice() })?;
                if (cap := eff_cap) {
                    const csym = cg.astIdentText(cap);
                    if (!std.mem.eql(u8, csym, "_")) {
                        let bvars = ManagedStringMap<bool>.init(cg.alloc);
                        findReferencedVarsInStmt(cg.pool, cg.source, arm.body, &bvars)?;
                        if (bvars.contains(csym)) {
                            bound_ident = csym;
                            let zcap = cg.bindLocalZigName(csym)?;
                            const pp: []const u8 = if (arm.is_capture_ptr) "*" else "";
                            pat_arm.appendFmt(" |{s}{s}|", .{ pp, zcap.asSlice() })?;
                        }
                    }
                }
            },
        }

        if (bound_ident.len > 0) {
            cg.setLocalZigType(bound_ident, "anytype")?;
            cg.block_locals.put(bound_ident, 1)?;
        }

        let body_str = OwnedBytes.init(cg.alloc);
        if (is_expr) {
            emitSwitchExprArmBody(cg, arm.body, &body_str)?;
        } else {
            emitStmtArmBody(cg, arm.body, &body_str)?;
        }

        if (bound_ident.len > 0) {
            * = cg.block_locals.remove(bound_ident);
        }
        cg.popScope();
        arms_code.appendFmt("{s} {s},\n", .{ pat_arm.asSlice(), body_str.asSlice() })?;
    }

    let all_enums = !is_pure_error_disc && aids.len > 0;
    let ei: usize = 0;
    while (all_enums && ei < aids.len) : (ei += 1) {
        const p = cg.pool.getMatchArm(aids[ei]).pat;
        if (p == NO_NODE) {
            all_enums = false;
            break;
        }
        switch (cg.pool.getPattern(p)) {
            .Enum => {},
            .Or => |or_range| {
                const pids = cg.pool.getIdSlice(or_range);
                let j: usize = 0;
                while (j < pids.len) : (j += 1) {
                    const is_e = switch (cg.pool.getPattern(pids[j])) { .Enum => true, else => false };
                    if (!is_e) { all_enums = false; break; }
                }
            },
            else => { all_enums = false; },
        }
    }
    if (!has_else && !is_exhaustive_enum && !is_exhaustive_small && !all_enums) {
        arms_code.appendSlice("else => unreachable,\n")?;
    }
    if (is_expr) {
        out.appendFmt("(switch ({s}) {{\n{s}}})", .{ disc_code.asSlice(), arms_code.asSlice() })?;
    } else {
        out.appendFmt("switch ({s}) {{\n{s}}}", .{ disc_code.asSlice(), arms_code.asSlice() })?;
    }
}

fn emitGeneralSwitch(
    cg: *Codegen,
    disc: u32,
    aids: []const u32,
    disc_cp_ty: TypeId,
    is_result_disc: bool,
    is_expr: bool,
    out: *OwnedBytes,
): RaiiColError!void {
    const sw_id = cg.nextTmp();
    let disc_code = emitExprToOwned(cg, disc)?;
    if (isSelfPtrReceiver(cg) && isSelfReceiverIdent(cg, disc)) {
        disc_code.appendSlice(".*")?;
    }

    let blk_label_buf = OwnedBytes.init(cg.alloc);
    blk_label_buf.appendFmt("__sw_blk_{d}", .{sw_id})?;
    const blk_label = blk_label_buf.asSlice();

    let has_ptr_capture = false;
    let has_null_arm = false;
    let hi: usize = 0;
    while (hi < aids.len) : (hi += 1) {
        const a = cg.pool.getMatchArm(aids[hi]);
        if (a.is_capture_ptr) has_ptr_capture = true;
        if (a.pat != NO_NODE && switch (cg.pool.getPattern(a.pat)) { .Null => true, else => false }) {
            has_null_arm = true;
        }
    }

    let disc_decl_buf = OwnedBytes.init(cg.alloc);
    if (has_ptr_capture) {
        disc_decl_buf.appendFmt("__disc_ptr_{d}", .{sw_id})?;
    } else {
        disc_decl_buf.appendFmt("__disc_{d}", .{sw_id})?;
    }
    const disc_decl_var = disc_decl_buf.asSlice();

    let disc_var_buf = OwnedBytes.init(cg.alloc);
    if (has_ptr_capture) {
        disc_var_buf.appendFmt("{s}.*", .{disc_decl_var})?;
    } else {
        disc_var_buf.appendSlice(disc_decl_var)?;
    }
    const disc_var = disc_var_buf.asSlice();

    let ok_cp_ty: TypeId = NO_NODE;
    let err_cp_ty: TypeId = NO_NODE;
    let err_variants = ManagedVec<CgStr>.init(cg.alloc);
    if (disc_cp_ty != NO_NODE) {
        switch (cg.pool.getType(disc_cp_ty)) {
            .ResultType => |rt| {
                ok_cp_ty = if (rt.ok_ty != NO_NODE) switch (cg.pool.getType(rt.ok_ty)) { .Optional => |in| in, else => rt.ok_ty } else NO_NODE;
                err_cp_ty = errorTypeToCpType(cg, rt.err_ty)?;
                collectErrVariantsForType(cg, rt.err_ty, &err_variants)?;
            },
            .ErrorUnion => |ok_t| {
                ok_cp_ty = if (ok_t != NO_NODE) switch (cg.pool.getType(ok_t)) { .Optional => |in| in, else => ok_t } else NO_NODE;
                const ae_id = cg.pool.makeIdent(Span.empty(), "anyerror")?;
                err_cp_ty = cg.pool.pushType(TypeNode{ Ref: ae_id })?;
            },
            .Optional => |in| { ok_cp_ty = in; },
            .Ref => |ename| {
                const sym = cg.astIdentText(ename);
                ok_cp_ty = disc_cp_ty;
                if (eid := cg.enum_defs.get(sym)) {
                    const vids = cg.pool.getIdSlice(cg.pool.getEnum(eid).variants);
                    let vi: usize = 0;
                    while (vi < vids.len) : (vi += 1) {
                        err_variants.push(cg.internStr(cg.astIdentText(cg.pool.getEnumVariant(vids[vi]).ident))?)?;
                    }
                } else if (esid := cg.error_sets.get(sym)) {
                    const vids = cg.pool.getIdSlice(cg.pool.getErrorSet(esid).variants);
                    let vi: usize = 0;
                    while (vi < vids.len) : (vi += 1) {
                        err_variants.push(cg.internStr(cg.astIdentText(cg.pool.getIdent(vids[vi])))?)?;
                    }
                }
            },
            else => { ok_cp_ty = disc_cp_ty; },
        }
    }

    const disc_is_opt = disc_cp_ty != NO_NODE && switch (cg.pool.getType(disc_cp_ty)) { .Optional => true, else => false };
    let arms_code = OwnedBytes.init(cg.alloc);
    let ai: usize = 0;
    while (ai < aids.len) : (ai += 1) {
        const arm = cg.pool.getMatchArm(aids[ai]);
        let bound_types = ManagedVec<BoundPatType>.init(cg.alloc);
        const is_err_pat = is_result_disc && isErrPattern(cg, arm.pat, &err_variants);

        cg.pushScope()?;
        let outer_cond = OwnedBytes.init(cg.alloc);
        let inner_setup = OwnedBytes.init(cg.alloc);
        let pat_cond = OwnedBytes.init(cg.alloc);
        let pat_binds = OwnedBytes.init(cg.alloc);

        const is_wc = arm.pat != NO_NODE && switch (cg.pool.getPattern(arm.pat)) { .Wildcard => true, else => false };
        const is_null_p = arm.pat != NO_NODE && switch (cg.pool.getPattern(arm.pat)) { .Null => true, else => false };

        if (is_wc) {
            outer_cond.appendSlice("true")?;
            pat_cond.appendSlice("true")?;
        } else if (is_null_p) {
            outer_cond.appendFmt("cp_is_null_val({s})", .{disc_var})?;
            pat_cond.appendSlice("true")?;
        } else if (is_err_pat) {
            let ev_buf = OwnedBytes.init(cg.alloc);
            ev_buf.appendFmt("__err_v_{d}", .{sw_id})?;
            const actual_pat = switch (cg.pool.getPattern(arm.pat)) { .Err => |in| in, else => arm.pat };
            emitPatternMatch(cg, ev_buf.asSlice(), &err_variants, actual_pat, &bound_types, err_cp_ty, &pat_cond, &pat_binds)?;
            outer_cond.appendFmt("(!cp_has_ok_val({s}) and !cp_is_null_val({s}))", .{ disc_var, disc_var })?;
            inner_setup.appendFmt("const {s} = cp_unwrap_err_val({s}); _ = &{s}; ", .{ ev_buf.asSlice(), disc_var, ev_buf.asSlice() })?;
        } else if (is_result_disc || disc_is_opt || has_null_arm) {
            let ov_buf = OwnedBytes.init(cg.alloc);
            ov_buf.appendFmt("__ok_v_{d}", .{sw_id})?;
            emitPatternMatch(cg, ov_buf.asSlice(), &err_variants, arm.pat, &bound_types, ok_cp_ty, &pat_cond, &pat_binds)?;
            outer_cond.appendFmt("cp_has_ok_val({s})", .{disc_var})?;
            inner_setup.appendFmt("const {s} = cp_unwrap_ok_val({s}); _ = &{s}; ", .{ ov_buf.asSlice(), disc_var, ov_buf.asSlice() })?;
        } else {
            emitPatternMatch(cg, disc_var, &err_variants, arm.pat, &bound_types, ok_cp_ty, &pat_cond, &pat_binds)?;
            outer_cond.appendSlice("true")?;
        }

        let cap_tracked: []const u8 = "";
        if (cap := arm.capture) {
            const csym = cg.astIdentText(cap);
            if (!std.mem.eql(u8, csym, "_")) {
                let zcap = cg.bindLocalZigName(csym)?;
                const pp: []const u8 = if (arm.is_capture_ptr) "*" else "";
                let added = false;
                if (arm.pat != NO_NODE) {
                    switch (cg.pool.getPattern(arm.pat)) {
                        .Enum => |epid| {
                            const ep = cg.pool.getEnumPattern(epid);
                            if (ep.fields == null && ep.tuple_pats == null) {
                                const en = cg.astIdentText(ep.enum_name);
                                const vn = cg.astIdentText(ep.variant_name);
                                if (en.len == 0) {
                                    pat_binds.appendFmt("const {s} = switch ({s}) {{ .{s} => |{s}__cp_cap| __cp_cap, else => unreachable }}; _ = &{s}; ", .{ zcap.asSlice(), disc_var, vn, pp, zcap.asSlice() })?;
                                } else {
                                    pat_binds.appendFmt("const {s} = switch ({s}) {{ {s}.{s} => |{s}__cp_cap| __cp_cap, else => unreachable }}; _ = &{s}; ", .{ zcap.asSlice(), disc_var, en, vn, pp, zcap.asSlice() })?;
                                }
                                added = true;
                            }
                        },
                        .Or => |or_range| {
                            const pids = cg.pool.getIdSlice(or_range);
                            let tag_arms = OwnedBytes.init(cg.alloc);
                            let all_e = pids.len > 0;
                            let j: usize = 0;
                            while (j < pids.len) : (j += 1) {
                                switch (cg.pool.getPattern(pids[j])) {
                                    .Enum => |epid| {
                                        const ep = cg.pool.getEnumPattern(epid);
                                        const en = cg.astIdentText(ep.enum_name);
                                        const vn = cg.astIdentText(ep.variant_name);
                                        if (!tag_arms.isEmpty()) tag_arms.appendSlice(", ")?;
                                        if (en.len == 0) {
                                            tag_arms.appendFmt(".{s} => |{s}__cp_cap| __cp_cap", .{ vn, pp })?;
                                        } else {
                                            tag_arms.appendFmt("{s}.{s} => |{s}__cp_cap| __cp_cap", .{ en, vn, pp })?;
                                        }
                                    },
                                    else => { all_e = false; break; },
                                }
                            }
                            if (all_e && !tag_arms.isEmpty()) {
                                pat_binds.appendFmt("const {s} = switch ({s}) {{ {s}, else => unreachable }}; _ = &{s}; ", .{ zcap.asSlice(), disc_var, tag_arms.asSlice(), zcap.asSlice() })?;
                                added = true;
                            }
                        },
                        else => {},
                    }
                }
                if (!added) {
                    if (arm.is_capture_ptr) {
                        pat_binds.appendFmt("const {s} = &({s}); _ = &{s}; ", .{ zcap.asSlice(), disc_var, zcap.asSlice() })?;
                    } else {
                        pat_binds.appendFmt("const {s} = {s}; _ = &{s}; ", .{ zcap.asSlice(), disc_var, zcap.asSlice() })?;
                    }
                }
                cg.block_locals.put(csym, 1)?;
                cap_tracked = csym;
            }
        }

        let bi: usize = 0;
        while (bi < bound_types.len) : (bi += 1) {
            const bn = cg.strSlice(bound_types.items[bi].name);
            cg.setVarType(bn, bound_types.items[bi].ty)?;
            cg.block_locals.put(bn, 1)?;
        }

        let guard_cond = if (arm.guard != NO_NODE) emitExprToOwned(cg, arm.guard)? else OwnedBytes.fromSlice(cg.alloc, "true")?;
        let body_code = OwnedBytes.init(cg.alloc);
        emitGeneralSwitchArmBody(cg, arm.body, blk_label, is_expr, &body_code)?;

        let bu: usize = 0;
        while (bu < bound_types.len) : (bu += 1) {
            * = cg.block_locals.remove(cg.strSlice(bound_types.items[bu].name));
        }
        if (cap_tracked.len > 0) * = cg.block_locals.remove(cap_tracked);
        cg.popScope();

        const pc_true = std.mem.eql(u8, pat_cond.asSlice(), "true");
        const gc_true = std.mem.eql(u8, guard_cond.asSlice(), "true");
        let inner_chk = OwnedBytes.init(cg.alloc);
        if (pc_true && gc_true) {
            inner_chk.appendFmt("{s}{s} {s}", .{ inner_setup.asSlice(), pat_binds.asSlice(), body_code.asSlice() })?;
        } else if (gc_true) {
            inner_chk.appendFmt("{s}if ({s}) {{ {s} {s} }}", .{ inner_setup.asSlice(), pat_cond.asSlice(), pat_binds.asSlice(), body_code.asSlice() })?;
        } else if (pc_true) {
            inner_chk.appendFmt("{s}{s} if ({s}) {{ {s} }}", .{ inner_setup.asSlice(), pat_binds.asSlice(), guard_cond.asSlice(), body_code.asSlice() })?;
        } else {
            inner_chk.appendFmt("{s}if ({s}) {{ {s} if ({s}) {{ {s} }} }}", .{ inner_setup.asSlice(), pat_cond.asSlice(), pat_binds.asSlice(), guard_cond.asSlice(), body_code.asSlice() })?;
        }

        if (std.mem.eql(u8, outer_cond.asSlice(), "true")) {
            arms_code.appendFmt("{{ {s} }} ", .{inner_chk.asSlice()})?;
        } else {
            arms_code.appendFmt("if ({s}) {{ {s} }} ", .{ outer_cond.asSlice(), inner_chk.asSlice() })?;
        }
    }

    let disc_init = OwnedBytes.init(cg.alloc);
    if (has_ptr_capture) {
        disc_init.appendFmt("&({s})", .{disc_code.asSlice()})?;
    } else {
        disc_init.appendSlice(disc_code.asSlice())?;
    }
    if (is_expr) {
        out.appendFmt("({s}: {{ const {s} = {s}; _ = &{s}; {s} unreachable; }})", .{
            blk_label, disc_decl_var, disc_init.asSlice(), disc_decl_var, arms_code.asSlice(),
        })?;
    } else {
        out.appendFmt("{s}: {{ const {s} = {s}; _ = &{s}; {s} }}", .{
            blk_label, disc_decl_var, disc_init.asSlice(), disc_decl_var, arms_code.asSlice(),
        })?;
    }
}

fn isErrPattern(cg: *Codegen, pat_id: PatternId, err_variants: *ManagedVec<CgStr>): bool {
    if (pat_id == NO_NODE) return false;
    switch (cg.pool.getPattern(pat_id)) {
        .Err => return true,
        .Enum => |epid| {
            const ep = cg.pool.getEnumPattern(epid);
            const en = cg.astIdentText(ep.enum_name);
            const vn = cg.astIdentText(ep.variant_name);
            return std.mem.eql(u8, en, "err")
                || std.mem.eql(u8, en, "error")
                || cg.error_sets.contains(en)
                || (vn.len > 0 && vecContainsStr(cg, err_variants, vn));
        },
        .Or => |or_range| {
            const pids = cg.pool.getIdSlice(or_range);
            if (pids.len == 0) return false;
            let i: usize = 0;
            while (i < pids.len) : (i += 1) {
                if (!isErrPattern(cg, pids[i], err_variants)) return false;
            }
            return true;
        },
        else => return false,
    }
}

fn emitGeneralSwitchArmBody(
    cg: *Codegen,
    body: StmtId,
    blk_label: []const u8,
    is_expr: bool,
    out: *OwnedBytes,
): RaiiColError!void {
    if (body == NO_NODE) {
        if (is_expr) {
            out.appendFmt("break :{s} {{}};", .{blk_label})?;
        } else {
            out.appendFmt("break :{s};", .{blk_label})?;
        }
        return;
    }
    if (is_expr) {
        switch (cg.pool.getStmt(body)) {
            .Expr => |e| {
                let ec = emitExprToOwned(cg, e)?;
                out.appendFmt("break :{s} cp_val({s});", .{ blk_label, ec.asSlice() })?;
            },
            .Return => {
                const case_start = cg.current_case_content.content.len;
                const case_nl = cg.current_case_content.newline_count;
                emitStmt(cg, body)?;
                out.appendSlice(std.mem.trim(u8, cg.current_case_content.asSlice()[case_start..], " \t\r\n"))?;
                cg.current_case_content.content.truncate(case_start);
                cg.current_case_content.newline_count = case_nl;
            },
            .Block => |b| emitGeneralExprBlockBody(cg, b.body, blk_label, out)?,
            .UnsafeBlock => |b| emitGeneralExprBlockBody(cg, b.body, blk_label, out)?,
            .ArenaBlock => |b| emitGeneralExprBlockBody(cg, b.body, blk_label, out)?,
            else => {
                const case_start = cg.current_case_content.content.len;
                const case_nl = cg.current_case_content.newline_count;
                emitStmt(cg, body)?;
                const s_str = std.mem.trim(u8, cg.current_case_content.asSlice()[case_start..], " \t\r\n");
                out.appendFmt("{s} break :{s} {{}};", .{ s_str, blk_label })?;
                cg.current_case_content.content.truncate(case_start);
                cg.current_case_content.newline_count = case_nl;
            },
        }
    } else {
        const case_start = cg.current_case_content.content.len;
        const case_nl = cg.current_case_content.newline_count;
        switch (cg.pool.getStmt(body)) {
            .Block => |b| {
                const sids = cg.pool.getIdSlice(b.body);
                let i: usize = 0;
                while (i < sids.len) : (i += 1) emitStmt(cg, sids[i])?;
            },
            else => emitStmt(cg, body)?,
        }
        const s_str = std.mem.trim(u8, cg.current_case_content.asSlice()[case_start..], " \t\r\n");
        if (std.mem.endsWith(u8, s_str, "return;")
            || std.mem.indexOf(u8, s_str, "\nreturn") != null
            || std.mem.startsWith(u8, s_str, "return "))
        {
            out.appendSlice(s_str)?;
        } else {
            out.appendFmt("{s} break :{s};", .{ s_str, blk_label })?;
        }
        cg.current_case_content.content.truncate(case_start);
        cg.current_case_content.newline_count = case_nl;
    }
}

fn emitGeneralExprBlockBody(cg: *Codegen, body_range: IdRange, blk_label: []const u8, out: *OwnedBytes): RaiiColError!void {
    const case_start = cg.current_case_content.content.len;
    const case_nl = cg.current_case_content.newline_count;
    const sids = cg.pool.getIdSlice(body_range);
    let idx: usize = 0;
    while (idx < sids.len) : (idx += 1) {
        if (idx + 1 == sids.len) {
            switch (cg.pool.getStmt(sids[idx])) {
                .Expr => |e| {
                    let ec = emitExprToOwned(cg, e)?;
                    let brk = OwnedBytes.init(cg.alloc);
                    brk.appendFmt("break :{s} cp_val({s});", .{ blk_label, ec.asSlice() })?;
                    cg.writeToCase(brk.asSlice())?;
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
