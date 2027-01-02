// cpc_cp/src/codegen/expr/error_flow_init.cp
// Split companion of `expr/error_flow.cp` (keeps both files <= 1,450 LOC).
// Handles `emitDiscardCatchStmt`, `emitBoxNewExpr`, `emitDowncastExpr`,
// and `emitEnumInitExpr` (struct/enum/union literal lowering).

import std from "std";
import {
    OwnedBytes, ManagedStringMap, RaiiColError,
} from "cap:col";
import { Span, NO_NODE } from "../../span.cp";
import {
    IdRange, Ident, TypeId, ExprId, StmtId, BinaryOp,
} from "../../ast.cp";
import { appendEscapedZigIdent } from "../zig_escape.cp";
import { Codegen, CgStr } from "../state.cp";
import {
    splitBeforeGenericOrCall, resolveTypeAliasSym, mapErrorType,
    isNativeErrorUnionErr, errorTypeToCpType, mapTypeName,
    resolveVarTypeName, substituteGenericType,
} from "../types_map.cp";
import { inferCpType } from "../types_infer.cp";
import { checkBorrowOnExpr } from "../borrow.cp";
import { emitStmt } from "../stmt.cp";
import { emitExprWithExpectedFieldType } from "./call_spawn.cp";
import { isControlFlowSnippet } from "./error_flow.cp";
import { emitExprToOwned, wrapRaiiMoveExpr } from "./mod.cp";

fn isAsciiUpper(b: u8): bool {
    return b >= 'A' && b <= 'Z';
}

fn isAsciiLower(b: u8): bool {
    return b >= 'a' && b <= 'z';
}

fn collectBlockStmtsTrimmed(cg: *Codegen, body: IdRange, out: *OwnedBytes): RaiiColError!void {
    const case_start = cg.current_case_content.content.len;
    const case_nl = cg.current_case_content.newline_count;
    const sids = cg.pool.getIdSlice(body);
    let i: usize = 0;
    while (i < sids.len) : (i += 1) {
        emitStmt(cg, sids[i])?;
    }
    out.appendSlice(std.mem.trim(u8, cg.current_case_content.asSlice()[case_start..], " \t\r\n"))?;
    cg.current_case_content.content.truncate(case_start);
    cg.current_case_content.newline_count = case_nl;
}

pub fn emitDiscardCatchStmt(
    cg: *Codegen,
    inner: ExprId,
    err_ident: Ident?,
    body: StmtId,
): RaiiColError!void {
    const old_try = cg.in_try_region;
    cg.in_try_region = false;
    const inner_ty = inferCpType(cg, inner)?;
    let exp = emitExprToOwned(cg, inner)?;
    cg.in_try_region = old_try;
    const id = cg.nextLambda();

    cg.pushScope()?;
    let err_bind = OwnedBytes.init(cg.alloc);
    if (eid := err_ident) {
        const esym = cg.astIdentText(eid);
        if (std.mem.eql(u8, esym, "_")) {
            err_bind.appendByte('_')?;
        } else {
            let bn = cg.bindLocalZigName(esym)?;
            err_bind.appendSlice(bn.asSlice())?;
        }
        if (inner_ty != NO_NODE && switch (cg.pool.getType(inner_ty)) { .ResultType => true, else => false }) {
            const rt = switch (cg.pool.getType(inner_ty)) { .ResultType => |r| r, else => unreachable };
            cg.setVarType(esym, errorTypeToCpType(cg, rt.err_ty)?)?;
            let ez = OwnedBytes.init(cg.alloc);
            mapErrorType(cg, rt.err_ty, &ez)?;
            cg.setLocalZigType(esym, ez.asSlice())?;
        } else {
            cg.setLocalZigType(esym, "anyerror")?;
        }
    } else {
        err_bind.appendFmt("__ce_{d}", .{id})?;
    }

    let catch_stmts = OwnedBytes.init(cg.alloc);
    if (body != NO_NODE) {
        switch (cg.pool.getStmt(body)) {
            .Block => |b| collectBlockStmtsTrimmed(cg, b.body, &catch_stmts)?,
            .UnsafeBlock => |b| collectBlockStmtsTrimmed(cg, b.body, &catch_stmts)?,
            .ArenaBlock => |b| collectBlockStmtsTrimmed(cg, b.body, &catch_stmts)?,
            .Expr => |e| {
                const is_assign = e != NO_NODE && switch (cg.pool.getExpr(e)) { .Bin => |b| b.op == BinaryOp.Assign, else => false };
                if (is_assign) {
                    const case_start = cg.current_case_content.content.len;
                    const case_nl = cg.current_case_content.newline_count;
                    emitStmt(cg, body)?;
                    catch_stmts.appendSlice(std.mem.trim(u8, cg.current_case_content.asSlice()[case_start..], " \t\r\n"))?;
                    cg.current_case_content.content.truncate(case_start);
                    cg.current_case_content.newline_count = case_nl;
                } else {
                    let ec = emitExprToOwned(cg, e)?;
                    if (isControlFlowSnippet(ec.asSlice())) {
                        catch_stmts.appendFmt("{s};", .{ec.asSlice()})?;
                    } else {
                        catch_stmts.appendFmt("_ = {s};", .{ec.asSlice()})?;
                    }
                }
            },
            else => {
                const case_start = cg.current_case_content.content.len;
                const case_nl = cg.current_case_content.newline_count;
                emitStmt(cg, body)?;
                catch_stmts.appendSlice(std.mem.trim(u8, cg.current_case_content.asSlice()[case_start..], " \t\r\n"))?;
                cg.current_case_content.content.truncate(case_start);
                cg.current_case_content.newline_count = case_nl;
            },
        }
    }
    cg.popScope();

    let is_native = true;
    if (inner_ty != NO_NODE) {
        switch (cg.pool.getType(inner_ty)) {
            .ResultType => |rt| { is_native = isNativeErrorUnionErr(cg, rt.err_ty)?; },
            else => {},
        }
    }
    let err_suppress = OwnedBytes.init(cg.alloc);
    if (!std.mem.eql(u8, err_bind.asSlice(), "_")) {
        err_suppress.appendFmt("_ = &{s}; ", .{err_bind.asSlice()})?;
    }

    let line = OwnedBytes.init(cg.alloc);
    if (is_native) {
        if (std.mem.eql(u8, catch_stmts.asSlice(), "unreachable;") && err_ident == null) {
            line.appendFmt("_ = ({s}) catch unreachable;", .{exp.asSlice()})?;
        } else {
            line.appendFmt("if ({s}) |_| {{}} else |{s}| {{ {s}{s} }}", .{
                exp.asSlice(), err_bind.asSlice(), err_suppress.asSlice(), catch_stmts.asSlice(),
            })?;
        }
    } else {
        line.appendFmt(
            "{{ const __r_{d} = {s}; if (comptime is_cp_result(@TypeOf(__r_{d}))) {{ switch (__r_{d}) {{ .ok => {{}}, .err => |{s}| {{ {s}{s} }} }} }} else {{ if (__r_{d}) |_| {{}} else |{s}| {{ {s}{s} }} }} }}",
            .{
                id, exp.asSlice(), id, id, err_bind.asSlice(), err_suppress.asSlice(), catch_stmts.asSlice(),
                id, err_bind.asSlice(), err_suppress.asSlice(), catch_stmts.asSlice(),
            },
        )?;
    }
    cg.writeToCase(line.asSlice())?;
}

pub fn emitBoxNewExpr(cg: *Codegen, inner: ExprId, out: *OwnedBytes): RaiiColError!void {
    if (cg.expected_box_trait.isEmpty()) {
        cg.reportErrorAt(Span.empty(), "Box.new(...) requires a known Box<dyn Trait> target type")?;
        out.appendByte('0')?;
        return;
    }
    const trait_name_buf = OwnedBytes.fromSlice(cg.alloc, cg.strSlice(cg.expected_box_trait))?;
    const trait_name = trait_name_buf.asSlice();
    let inner_unwrapped = inner;
    if (inner != NO_NODE) {
        switch (cg.pool.getExpr(inner)) {
            .Move => |mv| { inner_unwrapped = mv; },
            else => {},
        }
    }
    let cls_name: []const u8 = "";
    if (inner_unwrapped != NO_NODE) {
        switch (cg.pool.getExpr(inner_unwrapped)) {
            .Ident => |id| {
                const sym = cg.astIdentText(id);
                if (cg.moved_vars.contains(sym)) {
                    let msg = OwnedBytes.init(cg.alloc);
                    msg.appendFmt("Use of moved value '{s}'", .{sym})?;
                    cg.reportErrorAt(id.span, msg.asSlice())?;
                }
                if (cg.current_fn_params.contains(sym) && !cg.move_fn_params.contains(sym)) {
                    let msg = OwnedBytes.init(cg.alloc);
                    msg.appendFmt("Box.new() requires ownership of '{s}'; cannot box a borrowed reference", .{sym})?;
                    cg.reportErrorAt(id.span, msg.asSlice())?;
                }
                cls_name = resolveVarTypeName(cg, sym) orelse "";
            },
            .New => |nc| {
                if (nc.callee != NO_NODE) {
                    switch (cg.pool.getExpr(nc.callee)) {
                        .Ident => |cid| { cls_name = cg.astIdentText(cid); },
                        else => {},
                    }
                }
            },
            else => {
                const inf = inferCpType(cg, inner_unwrapped)?;
                if (inf != NO_NODE) {
                    switch (cg.pool.getType(inf)) {
                        .Ref => |cid| { cls_name = cg.astIdentText(cid); },
                        else => {},
                    }
                }
            },
        }
    }
    let implements = false;
    if (cid := cg.class_defs.get(cls_name)) {
        const impls = cg.pool.getIdSlice(cg.pool.getClass(cid).implements);
        let i: usize = 0;
        while (i < impls.len) : (i += 1) {
            if (std.mem.eql(u8, cg.astIdentText(cg.pool.getIdent(impls[i])), trait_name)) {
                implements = true;
                break;
            }
        }
    }
    if (!implements && cls_name.len > 0) {
        let msg = OwnedBytes.init(cg.alloc);
        msg.appendFmt("Type '{s}' does not implement trait '{s}' required by Box<dyn {s}>", .{ cls_name, trait_name, trait_name })?;
        cg.reportErrorAt(Span.empty(), msg.asSlice())?;
    }

    let inner_code = emitExprToOwned(cg, inner)?;
    let move_stmt = OwnedBytes.init(cg.alloc);
    if (inner != NO_NODE) {
        switch (cg.pool.getExpr(inner)) {
            .Ident => |id| {
                const sym = cg.astIdentText(id);
                cg.markMoved(sym)?;
                if (!cg.is_state_machine) {
                    if (owner := cg.resolveDropFlagVar(sym)) {
                        move_stmt.appendFmt("__{s}_moved = true; ", .{owner})?;
                    }
                }
            },
            else => {},
        }
    }
    const id = cg.nextLambda();
    out.appendFmt(
        "(blk_box_{d}: {{ const __b_ptr_{d} = {s}; {s}break :blk_box_{d} {s}{{ .ptr = @ptrCast(__b_ptr_{d}), .vtable = &vtable_{s}_{s} }}; }})",
        .{ id, id, inner_code.asSlice(), move_stmt.asSlice(), id, trait_name, id, trait_name, cls_name },
    )?;
}

pub fn emitDowncastExpr(cg: *Codegen, expr_id: ExprId, dcid: u32, out: *OwnedBytes): RaiiColError!void {
    const dc = cg.pool.getDowncastExpr(dcid);
    checkBorrowOnExpr(cg, expr_id)?;
    if (dc.obj != NO_NODE && dc.is_mut) {
        switch (cg.pool.getExpr(dc.obj)) {
            .Ident => |id| {
                const sym = cg.astIdentText(id);
                if (cg.current_fn_params.contains(sym) && !cg.mutable_fn_params.contains(sym)) {
                    let msg = OwnedBytes.init(cg.alloc);
                    msg.appendFmt("Cannot take mutable downcast borrow from read-only parameter '{s}'", .{sym})?;
                    cg.reportErrorAt(id.span, msg.asSlice())?;
                }
            },
            else => {},
        }
    }
    let obj_code = emitExprToOwned(cg, dc.obj)?;
    out.appendFmt("{s}.downcast({s})", .{ obj_code.asSlice(), cg.astIdentText(dc.target_ty) })?;
}

fn enumVariantIsVoid(cg: *Codegen, enum_id: u32, field_name: []const u8): bool {
    const vids = cg.pool.getIdSlice(cg.pool.getEnum(enum_id).variants);
    let i: usize = 0;
    while (i < vids.len) : (i += 1) {
        const v = cg.pool.getEnumVariant(vids[i]);
        if (std.mem.eql(u8, cg.astIdentText(v.ident), field_name)) {
            if (v.fields == null && v.tuple_type == NO_NODE && v.from_err == null) return true;
            if (v.tuple_type != NO_NODE && switch (cg.pool.getType(v.tuple_type)) { .Void => true, else => false }) return true;
        }
    }
    return false;
}

pub fn emitEnumInitExpr(cg: *Codegen, eiid: u32, out: *OwnedBytes): RaiiColError!void {
    const ei = cg.pool.getEnumInit(eiid);
    const ename_buf = OwnedBytes.fromSlice(cg.alloc, cg.astIdentText(ei.enum_name))?;
    const ename = ename_buf.asSlice();
    const vname_buf = OwnedBytes.fromSlice(cg.alloc, cg.astIdentText(ei.variant_name))?;
    const vname = vname_buf.asSlice();
    const fids = if (fr := ei.fields) cg.pool.getIdSlice(fr) else &.{};
    const tids = if (tr := ei.tuple_args) cg.pool.getIdSlice(tr) else &.{};

    // Case 1: Struct / class literal `Foo{ ... }` (`variant_name` empty, `enum_name` non-empty)
    if (vname.len == 0 && ename.len > 0) {
        const target_sym = resolveTypeAliasSym(cg, ename);
        const base_name = splitBeforeGenericOrCall(target_sym);
        let cls_id = cg.class_defs.get(base_name) orelse NO_NODE;
        if (cls_id == NO_NODE && (std.mem.eql(u8, base_name, "@This()") || std.mem.eql(u8, base_name, "Self"))) {
            if (!cg.current_class_name.isEmpty()) {
                cls_id = cg.class_defs.get(cg.strSlice(cg.current_class_name)) orelse NO_NODE;
            }
        }
        if (cls_id != NO_NODE && cg.pool.getClass(cls_id).is_static) {
            let msg = OwnedBytes.init(cg.alloc);
            msg.appendFmt("Cannot instantiate static class or struct '{s}'", .{ename})?;
            cg.reportErrorAt(ei.span, msg.asSlice())?;
        }

        let subst = ManagedStringMap<CgStr>.init(cg.alloc);
        let generic_args_match_self = true;
        if (lt_pos := std.mem.indexOfScalar(u8, target_sym, '<')) {
            if (target_sym[target_sym.len - 1] == '>' && cls_id != NO_NODE) {
                const gps = cg.pool.getIdSlice(cg.pool.getClass(cls_id).generic_params);
                const args_str = target_sym[lt_pos + 1 .. target_sym.len - 1];
                let gp_idx: usize = 0;
                let depth: i32 = 0;
                let start: usize = 0;
                let i: usize = 0;
                while (i <= args_str.len) : (i += 1) {
                    let sep = i == args_str.len;
                    if (!sep) {
                        const c = args_str[i];
                        if (c == '<' || c == '(' || c == '[' || c == '{') depth += 1;
                        else if (c == '>' || c == ')' || c == ']' || c == '}') depth -= 1;
                        else if (c == ',' && depth == 0) sep = true;
                    }
                    if (sep) {
                        const part = std.mem.trim(u8, args_str[start..i], " \t\r\n");
                        start = i + 1;
                        if (part.len == 0) continue;
                        if (gp_idx < gps.len) {
                            const gp = cg.pool.getGenericParam(gps[gp_idx]);
                            const pname = switch (gp) {
                                .Type => |gt| cg.astIdentText(gt.ident),
                                .Const => |gc| cg.astIdentText(gc.ident),
                            };
                            if (!std.mem.eql(u8, part, pname)) generic_args_match_self = false;
                            subst.put(pname, cg.internStr(part)?)?;
                        }
                        gp_idx += 1;
                    }
                }
                if (gp_idx != gps.len) generic_args_match_self = false;
            }
        }

        const has_generics = cls_id != NO_NODE && cg.pool.getClass(cls_id).generic_params.len > 0;
        let mapped_name = OwnedBytes.init(cg.alloc);
        if (!cg.current_class_name.isEmpty()
            && std.mem.eql(u8, cg.strSlice(cg.current_class_name), base_name)
            && generic_args_match_self
            && has_generics)
        {
            mapped_name.appendSlice("@This()")?;
        } else if (std.mem.indexOfScalar(u8, ename, '<') == null && has_generics) {
            let ret_matched = false;
            if (cg.current_fn_ret_ty != NO_NODE) {
                switch (cg.pool.getType(cg.current_fn_ret_ty)) {
                    .Ref => |rid| {
                        const rsym = cg.astIdentText(rid);
                        if (std.mem.startsWith(u8, rsym, base_name) && rsym.len > base_name.len && rsym[base_name.len] == '<') {
                            mapTypeName(cg, rsym, &mapped_name)?;
                            ret_matched = true;
                        }
                    },
                    else => {},
                }
            }
            if (!ret_matched) mapTypeName(cg, ename, &mapped_name)?;
        } else {
            mapTypeName(cg, ename, &mapped_name)?;
        }

        if (ei.tuple_args != null) {
            out.appendFmt("{s}{{ ", .{mapped_name.asSlice()})?;
            let i: usize = 0;
            while (i < tids.len) : (i += 1) {
                if (i > 0) out.appendSlice(", ")?;
                let raw = emitExprToOwned(cg, tids[i])?;
                wrapRaiiMoveExpr(cg, tids[i], raw.asSlice(), out)?;
            }
            out.appendSlice(" }")?;
            return;
        }

        const enum_id = cg.enum_defs.get(base_name) orelse NO_NODE;
        out.appendFmt("{s}{{ ", .{mapped_name.asSlice()})?;
        let idx: usize = 0;
        while (idx < fids.len) : (idx += 1) {
            if (idx > 0) out.appendSlice(", ")?;
            const f = cg.pool.getEnumInitField(fids[idx]);
            const fname_buf = OwnedBytes.fromSlice(cg.alloc, cg.astIdentText(f.key))?;
            const fname = fname_buf.asSlice();
            let field_ty: TypeId = NO_NODE;
            if (cls_id != NO_NODE) {
                const cfids = cg.pool.getIdSlice(cg.pool.getClass(cls_id).fields);
                let ci: usize = 0;
                while (ci < cfids.len) : (ci += 1) {
                    const cf = cg.pool.getField(cfids[ci]);
                    if (std.mem.eql(u8, cg.astIdentText(cf.ident), fname)) {
                        field_ty = if (subst.isEmpty()) cf.ty else substituteGenericType(cg, cf.ty, &subst)?;
                        break;
                    }
                }
            }
            const is_void_field = (field_ty != NO_NODE && switch (cg.pool.getType(field_ty)) {
                .Void => true,
                .Ref => |id| std.mem.eql(u8, cg.astIdentText(id), "void"),
                else => false,
            }) || (enum_id != NO_NODE && enumVariantIsVoid(cg, enum_id, fname));

            let raw_val = OwnedBytes.init(cg.alloc);
            if (field_ty != NO_NODE) {
                emitExprWithExpectedFieldType(cg, f.val, field_ty, &raw_val)?;
            } else {
                let rv = emitExprToOwned(cg, f.val)?;
                raw_val.appendSlice(rv.asSlice())?;
            }
            let val_code = OwnedBytes.init(cg.alloc);
            wrapRaiiMoveExpr(cg, f.val, raw_val.asSlice(), &val_code)?;
            out.appendByte('.')?;
            appendEscapedZigIdent(out, fname)?;
            out.appendSlice(" = ")?;
            if (std.mem.eql(u8, val_code.asSlice(), ".{}")
                && (is_void_field
                    || std.mem.eql(u8, fname, "null")
                    || std.mem.eql(u8, fname, "none")
                    || std.mem.eql(u8, fname, "void")))
            {
                out.appendSlice("{}")?;
            } else {
                out.appendSlice(val_code.asSlice())?;
            }
        }
        out.appendSlice(" }")?;
        return;
    }

    // Case 2: Anonymous `.Variant(...)` / `.{ ... }` (`enum_name` empty)
    if (ename.len == 0) {
        if (ei.tuple_args != null) {
            let is_known_payload = false;
            let is_expected_tuple = false;
            let slot: usize = 0;
            while (slot < cg.enum_defs.slotCount()) : (slot += 1) {
                if (!cg.enum_defs.isOccupied(slot)) continue;
                const en = cg.pool.getEnum(cg.enum_defs.valueAt(slot));
                const vids = cg.pool.getIdSlice(en.variants);
                let vi: usize = 0;
                while (vi < vids.len) : (vi += 1) {
                    const v = cg.pool.getEnumVariant(vids[vi]);
                    if (std.mem.eql(u8, cg.astIdentText(v.ident), vname) && v.tuple_type != NO_NODE) {
                        is_known_payload = true;
                        switch (cg.pool.getType(v.tuple_type)) { .Tuple => { is_expected_tuple = true; }, else => {} }
                    }
                }
            }
            const starts_lower = vname.len > 0 && isAsciiLower(vname[0]);
            if (tids.len == 0 || (!is_known_payload && starts_lower)) {
                out.appendFmt(".{s}(", .{vname})?;
                let i: usize = 0;
                while (i < tids.len) : (i += 1) {
                    if (i > 0) out.appendSlice(", ")?;
                    let a = emitExprToOwned(cg, tids[i])?;
                    out.appendSlice(a.asSlice())?;
                }
                out.appendByte(')')?;
                return;
            }
            if (tids.len == 1) {
                out.appendFmt(".{{ .{s} = ", .{vname})?;
                if (is_expected_tuple) {
                    switch (cg.pool.getExpr(tids[0])) {
                        .Array => |items| {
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
                        else => {
                            let a = emitExprToOwned(cg, tids[0])?;
                            out.appendSlice(a.asSlice())?;
                        },
                    }
                } else {
                    let a = emitExprToOwned(cg, tids[0])?;
                    out.appendSlice(a.asSlice())?;
                }
                out.appendSlice(" }")?;
                return;
            }
            out.appendFmt(".{{ .{s} = .{{ ", .{vname})?;
            let i: usize = 0;
            while (i < tids.len) : (i += 1) {
                if (i > 0) out.appendSlice(", ")?;
                let a = emitExprToOwned(cg, tids[i])?;
                out.appendSlice(a.asSlice())?;
            }
            out.appendSlice(" } }")?;
            return;
        }
        if (fids.len == 0) {
            if (vname.len == 0) {
                out.appendSlice(".{}")?;
            } else {
                out.appendFmt(".{s}", .{vname})?;
            }
            return;
        }
        let anon_cls: u32 = NO_NODE;
        let anon_enum: u32 = NO_NODE;
        if (cg.current_fn_ret_ty != NO_NODE) {
            switch (cg.pool.getType(cg.current_fn_ret_ty)) {
                .Ref => |rid| {
                    const b = splitBeforeGenericOrCall(cg.astIdentText(rid));
                    anon_cls = cg.class_defs.get(b) orelse NO_NODE;
                    anon_enum = cg.enum_defs.get(b) orelse NO_NODE;
                },
                else => {},
            }
        }
        if (anon_cls == NO_NODE && !cg.current_class_name.isEmpty()) {
            anon_cls = cg.class_defs.get(cg.strSlice(cg.current_class_name)) orelse NO_NODE;
        }
        let f_str = OwnedBytes.init(cg.alloc);
        let idx: usize = 0;
        while (idx < fids.len) : (idx += 1) {
            if (idx > 0) f_str.appendSlice(", ")?;
            const f = cg.pool.getEnumInitField(fids[idx]);
            const fname = cg.astIdentText(f.key);
            let field_ty: TypeId = NO_NODE;
            if (anon_cls != NO_NODE) {
                const cfids = cg.pool.getIdSlice(cg.pool.getClass(anon_cls).fields);
                let ci: usize = 0;
                while (ci < cfids.len) : (ci += 1) {
                    const cf = cg.pool.getField(cfids[ci]);
                    if (std.mem.eql(u8, cg.astIdentText(cf.ident), fname)) {
                        field_ty = cf.ty;
                        break;
                    }
                }
            }
            const is_void_f = (field_ty != NO_NODE && switch (cg.pool.getType(field_ty)) {
                .Void => true,
                .Ref => |id| std.mem.eql(u8, cg.astIdentText(id), "void"),
                else => false,
            }) || (anon_enum != NO_NODE && enumVariantIsVoid(cg, anon_enum, fname));
            let val_code = OwnedBytes.init(cg.alloc);
            if (field_ty != NO_NODE) {
                emitExprWithExpectedFieldType(cg, f.val, field_ty, &val_code)?;
            } else {
                let rv = emitExprToOwned(cg, f.val)?;
                val_code.appendSlice(rv.asSlice())?;
            }
            const fname_fresh = cg.astIdentText(f.key);
            f_str.appendByte('.')?;
            appendEscapedZigIdent(&f_str, fname_fresh)?;
            f_str.appendSlice(" = ")?;
            if (std.mem.eql(u8, val_code.asSlice(), ".{}")
                && (is_void_f || std.mem.eql(u8, fname_fresh, "null") || std.mem.eql(u8, fname_fresh, "none") || std.mem.eql(u8, fname_fresh, "void")))
            {
                f_str.appendSlice("{}")?;
            } else {
                f_str.appendSlice(val_code.asSlice())?;
            }
        }
        if (vname.len == 0) {
            out.appendFmt(".{{ {s} }}", .{f_str.asSlice()})?;
        } else {
            out.appendFmt(".{{ .{s} = .{{ {s} }} }}", .{ vname, f_str.asSlice() })?;
        }
        return;
    }

    // Case 3: Qualified `Enum.Variant(...)` / `Enum.Variant{ ... }` / `Enum.Variant`
    const resolved_e = resolveTypeAliasSym(cg, ename);
    const eid_opt = cg.enum_defs.get(ename) orelse cg.enum_defs.get(resolved_e);
    if (tids.len > 0) {
        let is_enum_variant = false;
        let is_expected_tuple = false;
        if (eid := eid_opt) {
            const en = cg.pool.getEnum(eid);
            const mids = cg.pool.getIdSlice(en.methods);
            let is_m = false;
            let mi: usize = 0;
            while (mi < mids.len) : (mi += 1) {
                if (std.mem.eql(u8, cg.astIdentText(cg.pool.getFunc(mids[mi]).ident), vname)) is_m = true;
            }
            const vids = cg.pool.getIdSlice(en.variants);
            let has_v = false;
            let vi: usize = 0;
            while (vi < vids.len) : (vi += 1) {
                const v = cg.pool.getEnumVariant(vids[vi]);
                if (std.mem.eql(u8, cg.astIdentText(v.ident), vname)) {
                    has_v = true;
                    if (v.tuple_type != NO_NODE) {
                        switch (cg.pool.getType(v.tuple_type)) { .Tuple => { is_expected_tuple = true; }, else => {} }
                    }
                }
            }
            is_enum_variant = !is_m && (has_v || vids.len == 0);
        } else if (cid := (cg.class_defs.get(ename) orelse cg.class_defs.get(resolved_e))) {
            const cd = cg.pool.getClass(cid);
            if (cd.is_union) {
                const fids_u = cg.pool.getIdSlice(cd.fields);
                let fi: usize = 0;
                while (fi < fids_u.len) : (fi += 1) {
                    if (std.mem.eql(u8, cg.astIdentText(cg.pool.getField(fids_u[fi]).ident), vname)) is_enum_variant = true;
                }
            }
        }
        if (!is_enum_variant) {
            out.appendFmt("{s}.{s}(", .{ ename, vname })?;
            let i: usize = 0;
            while (i < tids.len) : (i += 1) {
                if (i > 0) out.appendSlice(", ")?;
                let a = emitExprToOwned(cg, tids[i])?;
                out.appendSlice(a.asSlice())?;
            }
            out.appendByte(')')?;
            return;
        }
        out.appendFmt("{s}{{ .{s} = ", .{ ename, vname })?;
        if (tids.len == 1) {
            if (is_expected_tuple) {
                switch (cg.pool.getExpr(tids[0])) {
                    .Array => |items| {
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
                    else => {
                        let a = emitExprToOwned(cg, tids[0])?;
                        out.appendSlice(a.asSlice())?;
                    },
                }
            } else {
                let a = emitExprToOwned(cg, tids[0])?;
                out.appendSlice(a.asSlice())?;
            }
        } else {
            out.appendSlice(".{ ")?;
            let k: usize = 0;
            while (k < tids.len) : (k += 1) {
                if (k > 0) out.appendSlice(", ")?;
                let a = emitExprToOwned(cg, tids[k])?;
                out.appendSlice(a.asSlice())?;
            }
            out.appendSlice(" }")?;
        }
        out.appendSlice(" }")?;
        return;
    }

    if (fids.len == 0) {
        let is_method = false;
        let is_pure = true;
        if (eid := eid_opt) {
            const en = cg.pool.getEnum(eid);
            const mids = cg.pool.getIdSlice(en.methods);
            let mi: usize = 0;
            while (mi < mids.len) : (mi += 1) {
                if (std.mem.eql(u8, cg.astIdentText(cg.pool.getFunc(mids[mi]).ident), vname)) is_method = true;
            }
            const vids = cg.pool.getIdSlice(en.variants);
            let vi: usize = 0;
            while (vi < vids.len) : (vi += 1) {
                const v = cg.pool.getEnumVariant(vids[vi]);
                if (v.fields != null || v.tuple_type != NO_NODE || v.from_err != null) is_pure = false;
            }
        }
        if ((eid_opt == null || is_method) && ei.tuple_args != null) {
            out.appendFmt("{s}.{s}()", .{ ename, vname })?;
        } else if (eid_opt == null || is_pure) {
            out.appendFmt("{s}.{s}", .{ ename, vname })?;
        } else {
            out.appendFmt("{s}{{ .{s} = {{}} }}", .{ ename, vname })?;
        }
        return;
    }

    let vfields_opt: IdRange? = null;
    if (eid := eid_opt) {
        const vids = cg.pool.getIdSlice(cg.pool.getEnum(eid).variants);
        let vi: usize = 0;
        while (vi < vids.len) : (vi += 1) {
            const v = cg.pool.getEnumVariant(vids[vi]);
            if (std.mem.eql(u8, cg.astIdentText(v.ident), vname)) {
                vfields_opt = v.fields;
                break;
            }
        }
    }
    let f_str = OwnedBytes.init(cg.alloc);
    let idx: usize = 0;
    while (idx < fids.len) : (idx += 1) {
        if (idx > 0) f_str.appendSlice(", ")?;
        const f = cg.pool.getEnumInitField(fids[idx]);
        const fname = cg.astIdentText(f.key);
        let field_ty: TypeId = NO_NODE;
        if (vfr := vfields_opt) {
            const vfids = cg.pool.getIdSlice(vfr);
            let vi: usize = 0;
            while (vi < vfids.len) : (vi += 1) {
                const vf = cg.pool.getField(vfids[vi]);
                if (std.mem.eql(u8, cg.astIdentText(vf.ident), fname)) {
                    field_ty = vf.ty;
                    break;
                }
            }
        }
        let raw_val = OwnedBytes.init(cg.alloc);
        if (field_ty != NO_NODE) {
            emitExprWithExpectedFieldType(cg, f.val, field_ty, &raw_val)?;
        } else {
            let rv = emitExprToOwned(cg, f.val)?;
            raw_val.appendSlice(rv.asSlice())?;
        }
        const is_void_f = field_ty != NO_NODE && switch (cg.pool.getType(field_ty)) {
            .Void => true,
            .Ref => |id| std.mem.eql(u8, cg.astIdentText(id), "void"),
            else => false,
        };
        const fname_fresh = cg.astIdentText(f.key);
        f_str.appendByte('.')?;
        appendEscapedZigIdent(&f_str, fname_fresh)?;
        f_str.appendSlice(" = ")?;
        if (std.mem.eql(u8, raw_val.asSlice(), ".{}")
            && (is_void_f || std.mem.eql(u8, fname_fresh, "null") || std.mem.eql(u8, fname_fresh, "none") || std.mem.eql(u8, fname_fresh, "void")))
        {
            f_str.appendSlice("{}")?;
        } else {
            f_str.appendSlice(raw_val.asSlice())?;
        }
    }
    if (eid_opt == null && vname.len > 0 && isAsciiUpper(vname[0])) {
        out.appendFmt("{s}.{s}{{ {s} }}", .{ ename, vname, f_str.asSlice() })?;
    } else {
        out.appendFmt("{s}{{ .{s} = .{{ {s} }} }}", .{ ename, vname, f_str.asSlice() })?;
    }
}
