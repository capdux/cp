// cpc_cp/src/codegen/decl_class.cp
// 1:1 lossless port of `cpc/src/codegen/decl_class.rs` + trait/impl/function emission.
// Exports exact cross-module contract signatures:
//   - emitFunction(cg: *Codegen, fn_id: FuncId, in_container: bool): RaiiColError!void
//   - emitClassDecl(cg: *Codegen, cls_id: ClassId): RaiiColError!void
//   - emitTraitDecl(cg: *Codegen, tr_id: TraitDeclId): RaiiColError!void
//   - emitImplDecl(cg: *Codegen, imp_id: ImplDeclId): RaiiColError!void

import std from "std";
import { OwnedBytes, ManagedVec, ManagedStringMap, RaiiColError } from "cap:col";
import { Span, NO_NODE } from "../span.cp";
import { DiagnosticBag } from "../diagnostic.cp";
import {
    IdRange, Ident, FuncId, ClassId, EnumDeclId, TraitDeclId, ImplDeclId,
    ContainerTestId, Field, MetaItem, MetaArg, TypeNode, ExprId, Expr, Lit,
    VarDeclKind,
} from "../ast.cp";
import { parseModuleIntoPool } from "../modular_pool.cp";
import { Codegen, CgStr } from "./state.cp";
import { escapeZigIdent, lowerStructBody } from "./zig_escape.cp";
import { fnv1aTypeId, typeToDisplayString } from "./types_meta.cp";
import { mapTypeToOwned, mapTypeToZig } from "./types_map.cp";
import { emitExprToOwned } from "./expr/mod.cp";
import { emitStmt } from "./stmt.cp";
import { emitExprWithExpectedFieldType } from "./stmt_var.cp";
import { computeLastUsesBlock } from "./borrow.cp";
import { emitFunctionLogic } from "./actor.cp";
import { blockContainsIdent } from "./actor_cps.cp";
import {
    isTraitMethodObjectSafe, appendMangledTypeForImplNs, emitEnumDecl, emitEnumDeclInner,
} from "./decl_enum.cp";

// ============================================================================
// Required Public Cross-Module Contract Entry Points
// ============================================================================

/// Emits a top-level or container method function (`in_container` uses `cg.current_class_name`).
pub fn emitFunction(cg: *Codegen, fn_id: FuncId, in_container: bool): RaiiColError!void {
    if (in_container && !cg.current_class_name.isEmpty()) {
        const owner_buf = OwnedBytes.fromSlice(cg.alloc, cg.strSlice(cg.current_class_name))?;
        return emitFunctionLogic(cg, fn_id, owner_buf.asSlice());
    }
    return emitFunctionLogic(cg, fn_id, null);
}

pub fn emitClassDecl(cg: *Codegen, cls_id: ClassId): RaiiColError!void {
    return emitClassDeclInner(cg, cls_id, false);
}

fn isAnonSpaceOrDelim(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\r' || b == '\n' || b == '{' || b == '(';
}

/// 1:1 port of `Codegen::generate_zig_or_struct`:
/// If `raw` is an anonymous CP `struct { ... }` / `union { ... }` / `packed struct { ... }` /
/// `extern struct { ... }` expression, parses it into `cg.pool` and emits via `emitClassDeclInner(_, true)`.
/// Otherwise falls back to `lowerStructBody`.
pub fn emitZigOrStruct(cg: *Codegen, raw: []const u8, out: *OwnedBytes): RaiiColError!void {
    const trimmed = std.mem.trim(u8, raw, " \t\r\n");
    let layout_prefix: []const u8 = "";
    let rest = trimmed;
    if (std.mem.startsWith(u8, trimmed, "packed") && trimmed.len > 6 && (trimmed[6] == ' ' || trimmed[6] == '\t' || trimmed[6] == '\n')) {
        layout_prefix = "@packed ";
        rest = std.mem.trimStart(u8, trimmed[6..], " \t\r\n");
    } else if (std.mem.startsWith(u8, trimmed, "extern") && trimmed.len > 6 && (trimmed[6] == ' ' || trimmed[6] == '\t' || trimmed[6] == '\n')) {
        layout_prefix = "@c ";
        rest = std.mem.trimStart(u8, trimmed[6..], " \t\r\n");
    }

    const is_struct = std.mem.startsWith(u8, rest, "struct") && rest.len > 6 && isAnonSpaceOrDelim(rest[6]);
    const is_union = std.mem.startsWith(u8, rest, "union") && rest.len > 5 && isAnonSpaceOrDelim(rest[5]);
    if (is_struct || is_union) {
        if (brace_idx := std.mem.indexOfScalar(u8, rest, '{')) {
            let wrapped = OwnedBytes.init(cg.alloc);
            wrapped.appendSlice(layout_prefix)?;
            wrapped.appendSlice(std.mem.trimEnd(u8, rest[0..brace_idx], " \t\r\n"))?;
            wrapped.appendSlice(" __CpAnonStruct__ ")?;
            wrapped.appendSlice(rest[brace_idx..])?;

            let diags = DiagnosticBag.init(cg.alloc);
            const mod = parseModuleIntoPool(cg.alloc, cg.pool, wrapped.asSlice(), &diags)?;
            const items = cg.pool.getIdSlice(mod.body);
            if (!diags.hasErrors() && items.len > 0) {
                let cid_opt: ClassId? = null;
                switch (cg.pool.getItem(items[0])) {
                    .Decl => |did| switch (cg.pool.getDecl(did)) {
                        .Class => |cid| { cid_opt = cid; },
                        else => {},
                    },
                    else => {},
                }
                if (cid := cid_opt) {
                    const saved_out_len = cg.output.length();
                    const saved_out_nl = cg.output.newline_count;
                    const saved_indent = cg.indent_level;
                    let saved_case = OwnedBytes.fromSlice(cg.alloc, cg.current_case_content.asSlice())?;
                    const saved_sm = cg.is_state_machine;
                    const saved_is_cm = cg.is_class_method;
                    const saved_recv = cg.current_receiver_mode;
                    const saved_ret = cg.current_fn_ret_ty;
                    const saved_main = cg.is_main;
                    const prev_this_cls = cg.class_defs.get("@This()");

                    cg.indent_level = 0;
                    cg.is_state_machine = false;
                    cg.is_main = false;
                    cg.value_classes.put("@This()", 1)?;
                    cg.class_defs.put("@This()", cid)?;
                    emitClassDeclInner(cg, cid, true)?;

                    const emitted_raw = cg.output.asSlice()[saved_out_len..];
                    const emitted_trim = std.mem.trimEnd(u8, emitted_raw, " \t\r\n");
                    out.appendSlice(emitted_trim)?;

                    cg.output.content.truncate(saved_out_len);
                    cg.output.newline_count = saved_out_nl;
                    cg.indent_level = saved_indent;
                    cg.current_case_content.clear();
                    cg.current_case_content.pushStr(saved_case.asSlice())?;
                    cg.is_state_machine = saved_sm;
                    cg.is_class_method = saved_is_cm;
                    cg.current_receiver_mode = saved_recv;
                    cg.current_fn_ret_ty = saved_ret;
                    cg.is_main = saved_main;
                    if (prev := prev_this_cls) {
                        cg.class_defs.put("@This()", prev)?;
                    } else {
                        * = cg.class_defs.remove("@This()");
                    }
                    return;
                }
            }
        }
    }

    const is_enum = std.mem.startsWith(u8, rest, "enum") && rest.len > 4 && isAnonSpaceOrDelim(rest[4]);
    if (is_enum) {
        if (brace_idx := std.mem.indexOfScalar(u8, rest, '{')) {
            const is_extern_enum = std.mem.startsWith(u8, trimmed, "extern") && trimmed.len > 6 && (trimmed[6] == ' ' || trimmed[6] == '\t' || trimmed[6] == '\n');
            const head = std.mem.trimEnd(u8, rest[0..brace_idx], " \t\r\n");
            let tag_suffix: []const u8 = "";
            if (lp := std.mem.indexOfScalar(u8, head, '(')) {
                tag_suffix = head[lp..];
            }
            let wrapped = OwnedBytes.init(cg.alloc);
            wrapped.appendSlice("enum __CpAnonEnum__")?;
            wrapped.appendSlice(tag_suffix)?;
            wrapped.appendByte(' ')?;
            wrapped.appendSlice(rest[brace_idx..])?;

            let diags = DiagnosticBag.init(cg.alloc);
            const mod = parseModuleIntoPool(cg.alloc, cg.pool, wrapped.asSlice(), &diags)?;
            const items = cg.pool.getIdSlice(mod.body);
            if (!diags.hasErrors() && items.len > 0) {
                let eid_opt: EnumDeclId? = null;
                switch (cg.pool.getItem(items[0])) {
                    .Decl => |did| switch (cg.pool.getDecl(did)) {
                        .Enum => |eid| { eid_opt = eid; },
                        else => {},
                    },
                    else => {},
                }
                if (eid := eid_opt) {
                    const saved_out_len = cg.output.length();
                    const saved_out_nl = cg.output.newline_count;
                    const saved_indent = cg.indent_level;
                    let saved_case = OwnedBytes.fromSlice(cg.alloc, cg.current_case_content.asSlice())?;
                    const saved_sm = cg.is_state_machine;
                    const saved_is_cm = cg.is_class_method;
                    const saved_recv = cg.current_receiver_mode;
                    const saved_ret = cg.current_fn_ret_ty;
                    const saved_main = cg.is_main;
                    const prev_this_en = cg.enum_defs.get("@This()");

                    cg.indent_level = 0;
                    cg.is_state_machine = false;
                    cg.is_main = false;
                    cg.enum_defs.put("@This()", eid)?;
                    emitEnumDeclInner(cg, eid, true)?;

                    const emitted_raw = cg.output.asSlice()[saved_out_len..];
                    const emitted_trim = std.mem.trimEnd(u8, emitted_raw, " \t\r\n");
                    if (is_extern_enum && std.mem.startsWith(u8, emitted_trim, "enum")) {
                        out.appendSlice("extern ")?;
                    }
                    out.appendSlice(emitted_trim)?;

                    cg.output.content.truncate(saved_out_len);
                    cg.output.newline_count = saved_out_nl;
                    cg.indent_level = saved_indent;
                    cg.current_case_content.clear();
                    cg.current_case_content.pushStr(saved_case.asSlice())?;
                    cg.is_state_machine = saved_sm;
                    cg.is_class_method = saved_is_cm;
                    cg.current_receiver_mode = saved_recv;
                    cg.current_fn_ret_ty = saved_ret;
                    cg.is_main = saved_main;
                    if (prev := prev_this_en) {
                        cg.enum_defs.put("@This()", prev)?;
                    } else {
                        * = cg.enum_defs.remove("@This()");
                    }
                    return;
                }
            }
        }
    }

    let lowered = lowerStructBody(cg.alloc, raw)?;
    out.appendSlice(lowered.asSlice())?;
}

// ============================================================================
// Trait & Impl Declaration Emission (`emitTraitDecl`, `emitImplDecl`)
// ============================================================================

pub fn emitTraitDecl(cg: *Codegen, tr_id: TraitDeclId): RaiiColError!void {
    const tr = cg.pool.getTrait(tr_id);
    const tname_buf = OwnedBytes.fromSlice(cg.alloc, cg.astIdentText(tr.ident))?;
    const tname = tname_buf.asSlice();
    const gp_ids = cg.pool.getIdSlice(tr.generic_params);

    if (gp_ids.len > 0) {
        let gp_str = OwnedBytes.init(cg.alloc);
        let gi: usize = 0;
        while (gi < gp_ids.len) : (gi += 1) {
            if (gi > 0) gp_str.appendSlice(", ")?;
            switch (cg.pool.getGenericParam(gp_ids[gi])) {
                .Const => |gc| {
                    const mty = mapTypeToOwned(cg, gc.ty)?;
                    gp_str.appendFmt("comptime {s}: {s}", .{ cg.astIdentText(gc.ident), mty.asSlice() })?;
                },
                .Type => |gt| {
                    gp_str.appendFmt("comptime {s}: type", .{cg.astIdentText(gt.ident)})?;
                },
            }
        }
        let hdr = OwnedBytes.init(cg.alloc);
        hdr.appendFmt("pub fn {s}({s}) type {{", .{ tname, gp_str.asSlice() })?;
        cg.writeln(hdr.asSlice())?;
        cg.indent();
        gi = 0;
        while (gi < gp_ids.len) : (gi += 1) {
            const gname = switch (cg.pool.getGenericParam(gp_ids[gi])) {
                .Const => |gc| cg.astIdentText(gc.ident),
                .Type => |gt| cg.astIdentText(gt.ident),
            };
            let ul = OwnedBytes.init(cg.alloc);
            ul.appendFmt("_ = {s};", .{gname})?;
            cg.writeln(ul.asSlice())?;
        }
        cg.writeln("return struct {};")?;
        cg.dedent();
        cg.writeln("}\n")?;
        return;
    }

    let hdr = OwnedBytes.init(cg.alloc);
    hdr.appendFmt(
        "pub const {s} = struct {{ ptr: *anyopaque, vtable: *const @This().VTable, pub const VTable = struct {{",
        .{tname},
    )?;
    cg.writeln(hdr.asSlice())?;
    cg.indent();
    cg.writeln("__type_id: u64,")?;
    cg.writeln("__drop: *const fn(ptr: *anyopaque) void,")?;

    const mids = cg.pool.getIdSlice(tr.methods);
    let mi: usize = 0;
    while (mi < mids.len) : (mi += 1) {
        const m = cg.pool.getMethodSig(mids[mi]);
        if (!isTraitMethodObjectSafe(cg, m)) continue;
        let p_str = OwnedBytes.fromSlice(cg.alloc, "ptr: *anyopaque")?;
        const pids = cg.pool.getIdSlice(m.params);
        let pi: usize = 0;
        while (pi < pids.len) : (pi += 1) {
            const p = cg.pool.getParam(pids[pi]);
            const pname = cg.astIdentText(p.ident);
            if (std.mem.eql(u8, pname, "this") || std.mem.eql(u8, pname, "_")) continue;
            p_str.appendSlice(", ")?;
            mapTypeToZig(cg, p.ty, &p_str)?;
        }
        const ret = if (m.return_type != NO_NODE)
            mapTypeToOwned(cg, m.return_type)?
        else
            OwnedBytes.fromSlice(cg.alloc, "void")?;
        let vl = OwnedBytes.init(cg.alloc);
        if (ret.len > 0 && ret.asSlice()[0] == '!') {
            vl.appendFmt("{s}: *const fn({s}) anyerror{s},", .{ cg.astIdentText(m.ident), p_str.asSlice(), ret.asSlice() })?;
        } else {
            vl.appendFmt("{s}: *const fn({s}) {s},", .{ cg.astIdentText(m.ident), p_str.asSlice(), ret.asSlice() })?;
        }
        cg.writeln(vl.asSlice())?;
    }
    cg.dedent();
    cg.writeln("};")?;

    cg.indent();
    mi = 0;
    while (mi < mids.len) : (mi += 1) {
        const m = cg.pool.getMethodSig(mids[mi]);
        if (!isTraitMethodObjectSafe(cg, m)) continue;
        let fn_params = OwnedBytes.init(cg.alloc);
        fn_params.appendFmt("self: {s}", .{tname})?;
        let call_args = OwnedBytes.fromSlice(cg.alloc, "self.ptr")?;
        const pids = cg.pool.getIdSlice(m.params);
        let pi: usize = 0;
        while (pi < pids.len) : (pi += 1) {
            const p = cg.pool.getParam(pids[pi]);
            const pname = cg.astIdentText(p.ident);
            if (std.mem.eql(u8, pname, "this") || std.mem.eql(u8, pname, "_")) continue;
            const pty = mapTypeToOwned(cg, p.ty)?;
            const pname_now = cg.astIdentText(p.ident);
            fn_params.appendFmt(", {s}: {s}", .{ pname_now, pty.asSlice() })?;
            call_args.appendFmt(", {s}", .{pname_now})?;
        }
        const ret = if (m.return_type != NO_NODE)
            mapTypeToOwned(cg, m.return_type)?
        else
            OwnedBytes.fromSlice(cg.alloc, "void")?;
        const mname = cg.astIdentText(m.ident);
        let wl = OwnedBytes.init(cg.alloc);
        wl.appendFmt(
            "pub fn {s}({s}) {s} {{ return self.vtable.{s}({s}); }}",
            .{ mname, fn_params.asSlice(), ret.asSlice(), mname, call_args.asSlice() },
        )?;
        cg.writeln(wl.asSlice())?;
    }

    let dc_l = OwnedBytes.init(cg.alloc);
    dc_l.appendFmt(
        "pub fn downcast(__cp_self: {s}, comptime __CpTarget: type) ?*__CpTarget {{ if (__cp_self.vtable.__type_id == __CpTarget.__TYPE_ID) return @ptrCast(@alignCast(__cp_self.ptr)); return null; }}",
        .{tname},
    )?;
    cg.writeln(dc_l.asSlice())?;
    let di_l = OwnedBytes.init(cg.alloc);
    di_l.appendFmt("pub fn __cp_deinit(self: {s}) void {{ self.vtable.__drop(self.ptr); }}", .{tname})?;
    cg.writeln(di_l.asSlice())?;
    let rl_l = OwnedBytes.init(cg.alloc);
    rl_l.appendFmt("pub fn release(self: {s}) void {{ self.vtable.__drop(self.ptr); }}", .{tname})?;
    cg.writeln(rl_l.asSlice())?;
    cg.dedent();
    cg.writeln("};\n")?;
}

pub fn emitImplDecl(cg: *Codegen, imp_id: ImplDeclId): RaiiColError!void {
    const imp = cg.pool.getImpl(imp_id);
    const target_buf = OwnedBytes.fromSlice(cg.alloc, cg.astIdentText(imp.target_name))?;
    const target_name = target_buf.asSlice();
    const trait_buf = OwnedBytes.fromSlice(cg.alloc, cg.astIdentText(imp.trait_name))?;
    const trait_name = trait_buf.asSlice();
    const targs = cg.pool.getIdSlice(imp.trait_type_args);

    if (targs.len == 0 && cg.class_defs.contains(target_name)) {
        return;
    }
    let ns_name = OwnedBytes.init(cg.alloc);
    if (targs.len == 0) {
        ns_name.appendFmt("__cp_impl_{s}_for_{s}", .{ trait_name, target_name })?;
    } else {
        ns_name.appendFmt("__cp_impl_{s}_", .{trait_name})?;
        let i: usize = 0;
        while (i < targs.len) : (i += 1) {
            if (i > 0) ns_name.appendByte('_')?;
            appendMangledTypeForImplNs(cg, targs[i], &ns_name)?;
        }
        ns_name.appendFmt("_for_{s}", .{target_name})?;
    }

    let hdr = OwnedBytes.init(cg.alloc);
    hdr.appendFmt("pub const {s} = struct {{", .{ns_name.asSlice()})?;
    cg.writeln(hdr.asSlice())?;
    cg.indent();

    const mids = cg.pool.getIdSlice(imp.methods);
    let mi: usize = 0;
    while (mi < mids.len) : (mi += 1) {
        let m_copy = cg.pool.getFunc(mids[mi]);
        m_copy.is_pub = true;
        const pids = cg.pool.getIdSlice(m_copy.params);
        let has_recv = false;
        let pi: usize = 0;
        while (pi < pids.len) : (pi += 1) {
            const pn = cg.astIdentText(cg.pool.getParam(pids[pi]).ident);
            if (std.mem.eql(u8, pn, "_") || std.mem.eql(u8, pn, "this") || std.mem.eql(u8, pn, "self")) {
                has_recv = true;
                break;
            }
        }
        const uses_recv = blockContainsIdent(cg, m_copy.body, "_")?
            || blockContainsIdent(cg, m_copy.body, "this")?
            || blockContainsIdent(cg, m_copy.body, "self")?;
        if (!has_recv && !uses_recv) m_copy.is_static = true;
        const synth_fid = cg.pool.pushFunc(m_copy)?;
        emitFunctionLogic(cg, synth_fid, target_name)?;
    }

    cg.dedent();
    cg.writeln("};\n")?;
}

// ============================================================================
// Class / Struct / Union / Opaque Declaration Emission (`emitClassDeclInner`)
// ============================================================================

fn classHasMeta(cg: *Codegen, meta_r: IdRange, name: []const u8): bool {
    const metas = cg.pool.getIdSlice(meta_r);
    let i: usize = 0;
    while (i < metas.len) : (i += 1) {
        if (std.mem.eql(u8, cg.astIdentText(cg.pool.getMetaItem(metas[i]).name), name)) return true;
    }
    return false;
}

fn findMetaItem(cg: *Codegen, meta_r: IdRange, name: []const u8): MetaItem? {
    const metas = cg.pool.getIdSlice(meta_r);
    let i: usize = 0;
    while (i < metas.len) : (i += 1) {
        const m = cg.pool.getMetaItem(metas[i]);
        if (std.mem.eql(u8, cg.astIdentText(m.name), name)) return m;
    }
    return null;
}

fn metaFirstArgExpr(cg: *Codegen, m: MetaItem): ExprId {
    const aids = cg.pool.getIdSlice(m.args);
    if (aids.len == 0) return NO_NODE;
    switch (cg.pool.getMetaArg(aids[0])) {
        .Positional => |e| return e,
        .Named => |na| return na.val,
    }
}

fn fieldAlignStr(cg: *Codegen, f: Field): RaiiColError!OwnedBytes {
    let out = OwnedBytes.init(cg.alloc);
    if (m := findMetaItem(cg, f.meta, "align")) {
        const arg_e = metaFirstArgExpr(cg, m);
        if (arg_e != NO_NODE) {
            const code = emitExprToOwned(cg, arg_e)?;
            out.appendFmt(" align({s})", .{code.asSlice()})?;
        } else {
            out.appendSlice(" align(1)")?;
        }
    }
    return out;
}

pub fn emitContainerTest(cg: *Codegen, tb_id: ContainerTestId): RaiiColError!void {
    const tb = cg.pool.getContainerTest(tb_id);
    const saved_sm = cg.is_state_machine;
    const saved_depth = cg.current_scope_depth;
    const saved_idx = cg.current_stmt_idx;
    const saved_ret = cg.current_fn_ret_ty;
    let saved_case = OwnedBytes.fromSlice(cg.alloc, cg.current_case_content.asSlice())?;

    cg.is_state_machine = false;
    cg.current_scope_depth = 1;
    cg.current_stmt_idx = 0;
    const void_ty = cg.pool.pushType(TypeNode.Void)?;
    cg.current_fn_ret_ty = cg.pool.pushType(TypeNode{ ErrorUnion: void_ty })?;
    let stmt_counter: usize = 0;
    computeLastUsesBlock(cg, tb.body, &stmt_counter)?;
    cg.current_case_content.clear();

    const sids = cg.pool.getIdSlice(tb.body.body);
    let i: usize = 0;
    while (i < sids.len) : (i += 1) {
        emitStmt(cg, sids[i])?;
    }
    let body_copy = OwnedBytes.fromSlice(cg.alloc, cg.current_case_content.asSlice())?;

    cg.current_case_content.clear();
    cg.current_case_content.pushStr(saved_case.asSlice())?;
    cg.is_state_machine = saved_sm;
    cg.current_scope_depth = saved_depth;
    cg.current_stmt_idx = saved_idx;
    cg.current_fn_ret_ty = saved_ret;

    let hdr = OwnedBytes.init(cg.alloc);
    hdr.appendFmt("{s} {{", .{cg.astStrText(tb.header)})?;
    cg.writeln(hdr.asSlice())?;
    cg.indent();
    cg.output.pushStr(body_copy.asSlice())?;
    cg.dedent();
    cg.writeln("}")?;
}

pub fn emitClassDeclInner(cg: *Codegen, cls_id: ClassId, is_anon: bool): RaiiColError!void {
    const cls = cg.pool.getClass(cls_id);
    const cname_buf = OwnedBytes.fromSlice(cg.alloc, cg.astIdentText(cls.ident))?;
    const cname = cname_buf.asSlice();
    if (std.mem.eql(u8, cname, "Task")
        || std.mem.eql(u8, cname, "TypeInfo")
        || std.mem.eql(u8, cname, "FieldInfo")
        || std.mem.eql(u8, cname, "MethodInfo")
        || (!cg.is_lib_mode && std.mem.eql(u8, cname, "Box")))
    {
        return;
    }

    const saved_class_name = cg.current_class_name;
    cg.current_class_name = cg.internStr(if (is_anon) "@This()" else cname)?;

    const mids = cg.pool.getIdSlice(cls.methods);
    let has_cp_deinit = false;
    let has_cp_errdeinit = false;
    let mi: usize = 0;
    while (mi < mids.len) : (mi += 1) {
        const mn = cg.astIdentText(cg.pool.getFunc(mids[mi]).ident);
        if (std.mem.eql(u8, mn, "__cp_deinit")) has_cp_deinit = true;
        if (std.mem.eql(u8, mn, "__cp_errdeinit")) has_cp_errdeinit = true;
    }

    const is_c_abi = classHasMeta(cg, cls.meta, "extern")
        || classHasMeta(cg, cls.meta, "c")
        || classHasMeta(cg, cls.meta, "fix")
        || classHasMeta(cg, cls.meta, "packed")
        || classHasMeta(cg, cls.meta, "opaque");
    const needs_dropped_guard = has_cp_deinit && !is_c_abi && !cls.is_union && !cls.is_static;
    const needs_errdropped_guard = has_cp_errdeinit && !is_c_abi && !cls.is_union && !cls.is_static;

    const fids = cg.pool.getIdSlice(cls.fields);
    const ezids = cg.pool.getIdSlice(cls.extra_zig);
    const tbids = cg.pool.getIdSlice(cls.test_blocks);

    // Special `@root` top-level file struct
    if (classHasMeta(cg, cls.meta, "root")) {
        if ((cls.is_ref || classHasMeta(cg, cls.meta, "ref")) && !classHasMeta(cg, cls.meta, "value") && !is_c_abi) {
            cg.ref_classes.put(cname, 1)?;
        }
        let rh = OwnedBytes.init(cg.alloc);
        rh.appendFmt("pub const {s} = @This();\n", .{cname})?;
        cg.writeln(rh.asSlice())?;
        if (needs_dropped_guard) cg.writeln("__cp_dropped: bool = false,")?;
        if (needs_errdropped_guard) cg.writeln("__cp_errdropped: bool = false,")?;
        let fi: usize = 0;
        while (fi < fids.len) : (fi += 1) {
            const f = cg.pool.getField(fids[fi]);
            const esc_f = escapeZigIdent(cg.alloc, cg.astIdentText(f.ident))?;
            const fty = mapTypeToOwned(cg, f.ty)?;
            let fl = OwnedBytes.init(cg.alloc);
            if (f.default_expr != NO_NODE) {
                const dv = emitExprWithExpectedFieldType(cg, f.default_expr, f.ty)?;
                fl.appendFmt("{s}: {s} = {s},", .{ esc_f.asSlice(), fty.asSlice(), dv.asSlice() })?;
            } else {
                fl.appendFmt("{s}: {s},", .{ esc_f.asSlice(), fty.asSlice() })?;
            }
            cg.writeln(fl.asSlice())?;
        }
        prescanClassExtraZigTypeDecls(cg, cls.extra_zig)?;
        let emitted_methods = ManagedStringMap<u8>.init(cg.alloc);
        mi = 0;
        while (mi < cls.methods.len) : (mi += 1) {
            const m_id = cg.pool.getIdSlice(cls.methods)[mi];
            const m_name = cg.astIdentText(cg.pool.getFunc(m_id).ident);
            if (emitted_methods.contains(m_name)) continue;
            emitted_methods.put(m_name, 1)?;
            emitFunctionLogic(cg, m_id, cname)?;
        }
        emitClassExtraZig(cg, cls.extra_zig)?;
        let ti: usize = 0;
        while (ti < cls.test_blocks.len) : (ti += 1) {
            const tb_id = cg.pool.getIdSlice(cls.test_blocks)[ti];
            emitContainerTest(cg, tb_id)?;
        }
        emitRefCountIfRequested(cg, cls.meta)?;
        cg.current_class_name = saved_class_name;
        return;
    }

    const type_id = fnv1aTypeId(cname);
    const struct_kind = computeStructKind(cg, cls_id)?;
    const gp_ids = cg.pool.getIdSlice(cls.generic_params);
    const is_generic = !is_anon && gp_ids.len > 0;

    if (is_anon) {
        let hdr = OwnedBytes.init(cg.alloc);
        hdr.appendFmt("{s} {{", .{struct_kind.asSlice()})?;
        cg.writeln(hdr.asSlice())?;
    } else if (is_generic) {
        let p_str = OwnedBytes.init(cg.alloc);
        let gi: usize = 0;
        while (gi < gp_ids.len) : (gi += 1) {
            if (gi > 0) p_str.appendSlice(", ")?;
            switch (cg.pool.getGenericParam(gp_ids[gi])) {
                .Type => |gt| p_str.appendFmt("comptime {s}: type", .{cg.astIdentText(gt.ident)})?,
                .Const => |gc| {
                    const mty = mapTypeToOwned(cg, gc.ty)?;
                    p_str.appendFmt("comptime {s}: {s}", .{ cg.astIdentText(gc.ident), mty.asSlice() })?;
                },
            }
        }
        let hdr = OwnedBytes.init(cg.alloc);
        hdr.appendFmt("pub fn {s}({s}) type {{\n    return {s} {{", .{ cname, p_str.asSlice(), struct_kind.asSlice() })?;
        cg.writeln(hdr.asSlice())?;
        cg.indent();
    } else {
        const is_private_c = classHasMeta(cg, cls.meta, "c") && !cls.is_pub && !cg.modular_local_exports.contains(cname);
        const pub_p: []const u8 = if (is_private_c) "" else "pub ";
        let hdr = OwnedBytes.init(cg.alloc);
        hdr.appendFmt("{s}const {s} = {s} {{", .{ pub_p, cname, struct_kind.asSlice() })?;
        cg.writeln(hdr.asSlice())?;
    }
    cg.indent();

    if (al_m := findMetaItem(cg, cls.meta, "align")) {
        const ae = metaFirstArgExpr(cg, al_m);
        let al = OwnedBytes.init(cg.alloc);
        if (ae != NO_NODE) {
            const ac = emitExprToOwned(cg, ae)?;
            al.appendFmt("_align: [0]u8 align({s}) = undefined,", .{ac.asSlice()})?;
        } else {
            al.appendSlice("_align: [0]u8 align(1) = undefined,")?;
        }
        cg.writeln(al.asSlice())?;
    }

    const impl_ids = cg.pool.getIdSlice(cls.implements);
    const needs_trait_infra = impl_ids.len > 0 || classHasMeta(cg, cls.meta, "reflect");
    if (needs_trait_infra) {
        let tid_l = OwnedBytes.init(cg.alloc);
        tid_l.appendFmt("pub const __TYPE_ID: u64 = 0x{x:0>16};", .{type_id})?;
        cg.writeln(tid_l.asSlice())?;
    }
    let is_agent = false;
    let ii: usize = 0;
    while (ii < impl_ids.len) : (ii += 1) {
        if (std.mem.eql(u8, cg.astIdentText(cg.pool.getIdent(impl_ids[ii])), "Agent")) {
            is_agent = true;
            break;
        }
    }
    if (is_agent) cg.writeln("id: u32 = 0,")?;

    if (cls.is_static) {
        let fi: usize = 0;
        while (fi < fids.len) : (fi += 1) {
            const f = cg.pool.getField(fids[fi]);
            const esc_f = escapeZigIdent(cg.alloc, cg.astIdentText(f.ident))?;
            const fty = mapTypeToOwned(cg, f.ty)?;
            const align_s = fieldAlignStr(cg, f)?;
            const pub_p: []const u8 = if (f.is_pub) "pub " else "";
            let fl = OwnedBytes.init(cg.alloc);
            if (f.default_expr != NO_NODE) {
                const dv = emitExprWithExpectedFieldType(cg, f.default_expr, f.ty)?;
                fl.appendFmt("{s}var {s}: {s}{s} = {s};", .{ pub_p, esc_f.asSlice(), fty.asSlice(), align_s.asSlice(), dv.asSlice() })?;
            } else {
                fl.appendFmt("{s}var {s}: {s}{s} = undefined;", .{ pub_p, esc_f.asSlice(), fty.asSlice(), align_s.asSlice() })?;
            }
            cg.writeln(fl.asSlice())?;
        }
    } else {
        // Instance fields
        let fi: usize = 0;
        while (fi < fids.len) : (fi += 1) {
            const f = cg.pool.getField(fids[fi]);
            if (f.is_static) continue;
            const esc_f = escapeZigIdent(cg.alloc, cg.astIdentText(f.ident))?;
            const fty = mapTypeToOwned(cg, f.ty)?;
            const align_s = fieldAlignStr(cg, f)?;
            let fl = OwnedBytes.init(cg.alloc);
            if (f.default_expr != NO_NODE) {
                const dv = emitExprWithExpectedFieldType(cg, f.default_expr, f.ty)?;
                fl.appendFmt("{s}: {s}{s} = {s},", .{ esc_f.asSlice(), fty.asSlice(), align_s.asSlice(), dv.asSlice() })?;
            } else {
                fl.appendFmt("{s}: {s}{s},", .{ esc_f.asSlice(), fty.asSlice(), align_s.asSlice() })?;
            }
            cg.writeln(fl.asSlice())?;
        }
        if (needs_dropped_guard) cg.writeln("__cp_dropped: bool = false,")?;
        if (needs_errdropped_guard) cg.writeln("__cp_errdropped: bool = false,")?;

        // Heap-allocated class `_create` factory
        if (!cls.is_union
            && !classHasMeta(cg, cls.meta, "value")
            && !classHasMeta(cg, cls.meta, "packed")
            && !classHasMeta(cg, cls.meta, "extern")
            && !classHasMeta(cg, cls.meta, "opaque"))
        {
            let defs = OwnedBytes.init(cg.alloc);
            if (needs_dropped_guard) defs.appendSlice(" self_ptr.__cp_dropped = false;")?;
            if (needs_errdropped_guard) defs.appendSlice(" self_ptr.__cp_errdropped = false;")?;
            fi = 0;
            while (fi < fids.len) : (fi += 1) {
                const f = cg.pool.getField(fids[fi]);
                if (!f.is_static && f.default_expr != NO_NODE) {
                    const esc_f = escapeZigIdent(cg.alloc, cg.astIdentText(f.ident))?;
                    const dv = emitExprWithExpectedFieldType(cg, f.default_expr, f.ty)?;
                    defs.appendFmt(" self_ptr.{s} = {s};", .{ esc_f.asSlice(), dv.asSlice() })?;
                }
            }
            let cr_l = OwnedBytes.init(cg.alloc);
            cr_l.appendFmt(
                "\npub fn _create(allocator: std.mem.Allocator) !*@This() {{ const self_ptr = try allocator.create(@This()); self_ptr.* = undefined;{s} return self_ptr; }}",
                .{defs.asSlice()},
            )?;
            cg.writeln(cr_l.asSlice())?;
        }

        // Static fields
        fi = 0;
        while (fi < fids.len) : (fi += 1) {
            const f = cg.pool.getField(fids[fi]);
            if (!f.is_static) continue;
            const esc_f = escapeZigIdent(cg.alloc, cg.astIdentText(f.ident))?;
            const fty = mapTypeToOwned(cg, f.ty)?;
            const align_s = fieldAlignStr(cg, f)?;
            const pub_p: []const u8 = if (f.is_pub) "pub " else "";
            const tls_p: []const u8 = if (classHasMeta(cg, f.meta, "tls") || classHasMeta(cg, f.meta, "threadlocal")) "threadlocal " else "";
            let fl = OwnedBytes.init(cg.alloc);
            if (f.default_expr != NO_NODE) {
                const dv = emitExprWithExpectedFieldType(cg, f.default_expr, f.ty)?;
                fl.appendFmt("{s}{s}var {s}: {s}{s} = {s};", .{ pub_p, tls_p, esc_f.asSlice(), fty.asSlice(), align_s.asSlice(), dv.asSlice() })?;
            } else {
                fl.appendFmt("{s}{s}var {s}: {s}{s} = undefined;", .{ pub_p, tls_p, esc_f.asSlice(), fty.asSlice(), align_s.asSlice() })?;
            }
            cg.writeln(fl.asSlice())?;
        }
    }

    // Nested classes
    let ni: usize = 0;
    while (ni < cls.nested_classes.len) : (ni += 1) {
        const nc_id = cg.pool.getIdSlice(cls.nested_classes)[ni];
        emitClassDeclInner(cg, nc_id, false)?;
    }

    if (needs_trait_infra) {
        let bd = OwnedBytes.init(cg.alloc);
        bd.appendFmt(
            "pub fn __box_drop(ptr: *anyopaque) void {{ const self_ptr: *{s} = @ptrCast(@alignCast(ptr)); if (@hasDecl({s}, \"__cp_deinit\")) {{ self_ptr.__cp_deinit(); }} std.heap.page_allocator.destroy(self_ptr); }}",
            .{ cname, cname },
        )?;
        cg.writeln(bd.asSlice())?;
    }

    const owner_name: []const u8 = if (is_anon) "@This()" else cname;
    prescanClassExtraZigTypeDecls(cg, cls.extra_zig)?;
    let emitted_methods = ManagedStringMap<u8>.init(cg.alloc);
    mi = 0;
    while (mi < cls.methods.len) : (mi += 1) {
        const m_id = cg.pool.getIdSlice(cls.methods)[mi];
        const m_name = cg.astIdentText(cg.pool.getFunc(m_id).ident);
        if (emitted_methods.contains(m_name)) continue;
        emitted_methods.put(m_name, 1)?;
        emitFunctionLogic(cg, m_id, owner_name)?;
    }
    emitClassExtraZig(cg, cls.extra_zig)?;
    let ti: usize = 0;
    while (ti < cls.test_blocks.len) : (ti += 1) {
        const tb_id = cg.pool.getIdSlice(cls.test_blocks)[ti];
        emitContainerTest(cg, tb_id)?;
    }
    emitRefCountIfRequested(cg, cls.meta)?;

    cg.dedent();
    if (is_anon) {
        cg.writeln("}")?;
        cg.current_class_name = saved_class_name;
        return;
    }
    cg.writeln("};")?;
    if (is_generic) {
        cg.dedent();
        cg.writeln("}")?;
    }

    // Emit VTables for all implemented traits
    ii = 0;
    while (ii < cls.implements.len) : (ii += 1) {
        const impl_ident_id = cg.pool.getIdSlice(cls.implements)[ii];
        const tr_name = cg.astIdentText(cg.pool.getIdent(impl_ident_id));
        if (tr_id := cg.trait_defs.get(tr_name)) {
            const tr = cg.pool.getTrait(tr_id);
            let fields_str = OwnedBytes.init(cg.alloc);
            fields_str.appendFmt(".__type_id = {s}.__TYPE_ID, .__drop = &{s}.__box_drop", .{ cname, cname })?;
            const tmids = cg.pool.getIdSlice(tr.methods);
            let tmi: usize = 0;
            while (tmi < tmids.len) : (tmi += 1) {
                const tm = cg.pool.getMethodSig(tmids[tmi]);
                if (!isTraitMethodObjectSafe(cg, tm)) continue;
                const mn = cg.astIdentText(tm.ident);
                fields_str.appendFmt(", .{s} = @ptrCast(&{s}.{s})", .{ mn, cname, mn })?;
            }
            let vt_l = OwnedBytes.init(cg.alloc);
            vt_l.appendFmt(
                "const vtable_{s}_{s} = {s}.VTable {{ {s} }};",
                .{ tr_name, cname, tr_name, fields_str.asSlice() },
            )?;
            cg.writeln(vt_l.asSlice())?;
        }
    }
    cg.writeln("")?;
    cg.current_class_name = saved_class_name;
}

fn computeStructKind(cg: *Codegen, cls_id: ClassId): RaiiColError!OwnedBytes {
    const cls = cg.pool.getClass(cls_id);
    const is_extern = classHasMeta(cg, cls.meta, "extern")
        || classHasMeta(cg, cls.meta, "c")
        || classHasMeta(cg, cls.meta, "fix");
    const is_opaque = classHasMeta(cg, cls.meta, "opaque");
    const packed_opt = findMetaItem(cg, cls.meta, "packed");

    let out = OwnedBytes.init(cg.alloc);
    if (cls.is_union) {
        if (tag_m := findMetaItem(cg, cls.meta, "tag")) {
            const ae = metaFirstArgExpr(cg, tag_m);
            if (ae != NO_NODE) {
                const ts = emitExprToOwned(cg, ae)?;
                out.appendFmt("union({s})", .{ts.asSlice()})?;
            } else {
                out.appendSlice("union(enum)")?;
            }
        } else if (pm := packed_opt) {
            const ae = metaFirstArgExpr(cg, pm);
            if (ae != NO_NODE) {
                const ts = emitExprToOwned(cg, ae)?;
                out.appendFmt("packed union({s})", .{ts.asSlice()})?;
            } else {
                out.appendSlice("packed union")?;
            }
        } else if (is_extern) {
            out.appendSlice("extern union")?;
        } else if (is_opaque) {
            out.appendSlice("opaque")?;
        } else {
            out.appendSlice("union")?;
        }
    } else if (pm := packed_opt) {
        const ae = metaFirstArgExpr(cg, pm);
        if (ae != NO_NODE) {
            const ts = emitExprToOwned(cg, ae)?;
            out.appendFmt("packed struct({s})", .{ts.asSlice()})?;
        } else {
            out.appendSlice("packed struct")?;
        }
    } else if (is_extern) {
        out.appendSlice("extern struct")?;
    } else if (is_opaque) {
        out.appendSlice("opaque")?;
    } else {
        out.appendSlice("struct")?;
    }
    return out;
}

/// 1:1 port of `Codegen::lower_extra_zig_member`: parses single CP member declarations
/// (`const`/`var`/`struct`/`enum`/`type`) embedded inside containers into full Zig code,
/// falling back to `lowerStructBody` for raw Zig snippets.
pub fn lowerExtraZigMember(cg: *Codegen, raw_code: []const u8): RaiiColError!OwnedBytes {
    const code_copy = OwnedBytes.fromSlice(cg.alloc, raw_code)?;
    let diags = DiagnosticBag.init(cg.alloc);
    const mod = parseModuleIntoPool(cg.alloc, cg.pool, code_copy.asSlice(), &diags)?;
    let has_syntax_break = false;
    let di: usize = 0;
    while (di < diags.items.len) : (di += 1) {
        const dcode = diags.items.items[di].codeText(diags.pool.asSlice());
        if (std.mem.eql(u8, dcode, "E0100")
            || std.mem.eql(u8, dcode, "E0111")
            || std.mem.eql(u8, dcode, "E0199"))
        {
            has_syntax_break = true;
            break;
        }
    }
    const body_ids = cg.pool.getIdSlice(mod.body);
    if (!has_syntax_break && body_ids.len == 1) {
        switch (cg.pool.getItem(body_ids[0])) {
            .Stmt => |sid| switch (cg.pool.getStmt(sid)) {
                .Var => |vid| {
                    const v = cg.pool.getVarDecl(vid);
                    if (v.pat != NO_NODE && v.init_expr != NO_NODE) {
                        let ident_opt: Ident? = null;
                        switch (cg.pool.getPattern(v.pat)) {
                            .Ident => |id| { ident_opt = id; },
                            else => {},
                        }
                        if (ident := ident_opt) {
                            const ident_buf = OwnedBytes.fromSlice(cg.alloc, cg.astIdentText(ident))?;
                            const iname = ident_buf.asSlice();
                            if (!v.is_extern && v.kind == VarDeclKind.Const && iname.len > 0 && iname[0] >= 'A' && iname[0] <= 'Z') {
                                let all_caps = true;
                                let ci: usize = 0;
                                while (ci < iname.len) : (ci += 1) {
                                    if (iname[ci] >= 'a' && iname[ci] <= 'z') {
                                        all_caps = false;
                                        break;
                                    }
                                }
                                let is_type_const = false;
                                if (v.ty != NO_NODE) {
                                    is_type_const = switch (cg.pool.getType(v.ty)) {
                                        .Ref => |tid| std.mem.eql(u8, cg.astIdentText(tid), "type"),
                                        else => false,
                                    };
                                } else if (!all_caps) {
                                    is_type_const = switch (cg.pool.getExpr(v.init_expr)) {
                                        .Lit, .Array, .ArrayRepeat, .Object, .Dict, .EnumInit,
                                        .Template, .Bin, .Borrow, .Cast, .Move, .Index, .Slice => false,
                                        else => true,
                                    };
                                }
                                if (is_type_const) {
                                    const interned = cg.strSlice(cg.internStr(iname)?);
                                    cg.value_classes.put(interned, 1)?;
                                }
                            }
                            const pub_p: []const u8 = if (v.is_pub) "pub " else "";
                            const exp_p: []const u8 = if (v.is_export && !v.is_extern) "export " else "";
                            const tls_p: []const u8 = if (v.is_threadlocal) "threadlocal " else "";
                            const kw: []const u8 = if (v.kind == VarDeclKind.Const) "const" else "var";
                            let ty_str = OwnedBytes.init(cg.alloc);
                            if (v.ty != NO_NODE) {
                                const mty = mapTypeToOwned(cg, v.ty)?;
                                ty_str.appendFmt(": {s}", .{mty.asSlice()})?;
                            }
                            const saved_ct = cg.is_comptime;
                            const saved_cc = cg.in_container_const;
                            cg.is_comptime = true;
                            cg.in_container_const = true;
                            const raw_init = emitExprToOwned(cg, v.init_expr)?;
                            cg.is_comptime = saved_ct;
                            cg.in_container_const = saved_cc;

                            let is_slice_ty = std.mem.startsWith(u8, ty_str.asSlice(), ": []");
                            let is_fixed_arr = false;
                            if (v.ty != NO_NODE) {
                                switch (cg.pool.getType(v.ty)) {
                                    .Array, .SentinelSlice => { is_slice_ty = true; },
                                    .FixedArray => { is_fixed_arr = true; },
                                    .BorrowType => |bt| {
                                        if (bt.inner != NO_NODE) {
                                            switch (cg.pool.getType(bt.inner)) {
                                                .Array => { is_slice_ty = true; },
                                                else => {},
                                            }
                                        }
                                    },
                                    else => {},
                                }
                            }
                            const is_arr_init = switch (cg.pool.getExpr(v.init_expr)) {
                                .Array => true,
                                else => false,
                            };
                            let out = OwnedBytes.init(cg.alloc);
                            if (is_slice_ty && !is_fixed_arr && is_arr_init && std.mem.startsWith(u8, raw_init.asSlice(), ".{")) {
                                out.appendFmt(
                                    "{s}{s}{s}{s} {s}{s} = &{s};",
                                    .{ pub_p, exp_p, tls_p, kw, ident_buf.asSlice(), ty_str.asSlice(), raw_init.asSlice() },
                                )?;
                            } else {
                                out.appendFmt(
                                    "{s}{s}{s}{s} {s}{s} = {s};",
                                    .{ pub_p, exp_p, tls_p, kw, ident_buf.asSlice(), ty_str.asSlice(), raw_init.asSlice() },
                                )?;
                            }
                            return out;
                        }
                    }
                },
                else => {},
            },
            .Decl => |did| switch (cg.pool.getDecl(did)) {
                .Class => |nested_cid| {
                    const saved_out_len = cg.output.length();
                    const saved_out_nl = cg.output.newline_count;
                    const saved_indent = cg.indent_level;
                    let saved_case = OwnedBytes.fromSlice(cg.alloc, cg.current_case_content.asSlice())?;
                    const saved_sm = cg.is_state_machine;
                    const saved_is_cm = cg.is_class_method;
                    const saved_recv = cg.current_receiver_mode;
                    const saved_ret = cg.current_fn_ret_ty;
                    const saved_main = cg.is_main;

                    const ncls = cg.pool.getClass(nested_cid);
                    const nname_buf = OwnedBytes.fromSlice(cg.alloc, cg.astIdentText(ncls.ident))?;
                    const prev_cls = cg.class_defs.get(nname_buf.asSlice());
                    cg.indent_level = 0;
                    cg.is_state_machine = false;
                    cg.is_main = false;
                    cg.value_classes.put(nname_buf.asSlice(), 1)?;
                    cg.class_defs.put(nname_buf.asSlice(), nested_cid)?;
                    emitClassDeclInner(cg, nested_cid, false)?;

                    const res = OwnedBytes.fromSlice(cg.alloc, std.mem.trimEnd(u8, cg.output.asSlice()[saved_out_len..], " \t\r\n"))?;
                    cg.output.content.truncate(saved_out_len);
                    cg.output.newline_count = saved_out_nl;
                    cg.indent_level = saved_indent;
                    cg.current_case_content.clear();
                    cg.current_case_content.pushStr(saved_case.asSlice())?;
                    cg.is_state_machine = saved_sm;
                    cg.is_class_method = saved_is_cm;
                    cg.current_receiver_mode = saved_recv;
                    cg.current_fn_ret_ty = saved_ret;
                    cg.is_main = saved_main;
                    if (prev := prev_cls) {
                        cg.class_defs.put(nname_buf.asSlice(), prev)?;
                    } else {
                        * = cg.class_defs.remove(nname_buf.asSlice());
                    }
                    return res;
                },
                .Enum => |nested_eid| {
                    const saved_out_len = cg.output.length();
                    const saved_out_nl = cg.output.newline_count;
                    const saved_indent = cg.indent_level;
                    let saved_case = OwnedBytes.fromSlice(cg.alloc, cg.current_case_content.asSlice())?;
                    const saved_sm = cg.is_state_machine;
                    const saved_is_cm = cg.is_class_method;
                    const saved_recv = cg.current_receiver_mode;
                    const saved_ret = cg.current_fn_ret_ty;
                    const saved_main = cg.is_main;

                    cg.indent_level = 0;
                    cg.is_state_machine = false;
                    cg.is_main = false;
                    emitEnumDecl(cg, nested_eid)?;

                    const res = OwnedBytes.fromSlice(cg.alloc, std.mem.trimEnd(u8, cg.output.asSlice()[saved_out_len..], " \t\r\n"))?;
                    cg.output.content.truncate(saved_out_len);
                    cg.output.newline_count = saved_out_nl;
                    cg.indent_level = saved_indent;
                    cg.current_case_content.clear();
                    cg.current_case_content.pushStr(saved_case.asSlice())?;
                    cg.is_state_machine = saved_sm;
                    cg.is_class_method = saved_is_cm;
                    cg.current_receiver_mode = saved_recv;
                    cg.current_fn_ret_ty = saved_ret;
                    cg.is_main = saved_main;
                    return res;
                },
                .TypeAlias => |ta_id| {
                    const ta = cg.pool.getTypeAlias(ta_id);
                    const ta_name = OwnedBytes.fromSlice(cg.alloc, cg.astIdentText(ta.ident))?;
                    const target = mapTypeToOwned(cg, ta.target_ty)?;
                    const pub_p: []const u8 = if (ta.is_pub) "pub " else "";
                    let out = OwnedBytes.init(cg.alloc);
                    out.appendFmt("{s}const {s} = {s};", .{ pub_p, ta_name.asSlice(), target.asSlice() })?;
                    return out;
                },
                else => {},
            },
            else => {},
        }
    }
    return lowerStructBody(cg.alloc, code_copy.asSlice());
}

fn prescanClassExtraZigTypeDecls(cg: *Codegen, extra_zig_range: IdRange): RaiiColError!void {
    let zi: usize = 0;
    while (zi < extra_zig_range.len) : (zi += 1) {
        const ez_id = cg.pool.getIdSlice(extra_zig_range)[zi];
        let s = std.mem.trimStart(u8, cg.astStrText(cg.pool.getStr(ez_id)), " \t\r\n");
        if (std.mem.startsWith(u8, s, "pub ")) {
            s = std.mem.trimStart(u8, s[4..], " \t");
        }
        let rest: []const u8 = "";
        let is_const_decl = false;
        if (std.mem.startsWith(u8, s, "const ")) {
            rest = std.mem.trimStart(u8, s[6..], " \t");
            is_const_decl = true;
        } else if (std.mem.startsWith(u8, s, "struct ")) {
            rest = std.mem.trimStart(u8, s[7..], " \t");
        } else if (std.mem.startsWith(u8, s, "enum ")) {
            rest = std.mem.trimStart(u8, s[5..], " \t");
        } else if (std.mem.startsWith(u8, s, "union ")) {
            rest = std.mem.trimStart(u8, s[6..], " \t");
        } else if (std.mem.startsWith(u8, s, "type ")) {
            rest = std.mem.trimStart(u8, s[5..], " \t");
        } else {
            continue;
        }
        let end: usize = 0;
        while (end < rest.len && (std.ascii.isAlphanumeric(rest[end]) || rest[end] == '_')) : (end += 1) {}
        if (end == 0) continue;
        const name = rest[0..end];
        if (is_const_decl) {
            if (!(name[0] >= 'A' && name[0] <= 'Z')) continue;
            let all_caps = true;
            let ci: usize = 0;
            while (ci < name.len) : (ci += 1) {
                if (name[ci] >= 'a' && name[ci] <= 'z') {
                    all_caps = false;
                    break;
                }
            }
            if (all_caps) continue;
            const after = std.mem.trimStart(u8, rest[end..], " \t\r\n");
            if (after.len > 0 && after[0] == ':') {
                const ty_rest = std.mem.trimStart(u8, after[1..], " \t\r\n");
                const is_type_kw = std.mem.startsWith(u8, ty_rest, "type")
                    && (ty_rest.len == 4 || !(std.ascii.isAlphanumeric(ty_rest[4]) || ty_rest[4] == '_'));
                if (!is_type_kw) continue;
            }
        }
        const interned = cg.strSlice(cg.internStr(name)?);
        cg.value_classes.put(interned, 1)?;
    }
}

fn emitClassExtraZig(cg: *Codegen, extra_zig_range: IdRange): RaiiColError!void {
    let zi: usize = 0;
    while (zi < extra_zig_range.len) : (zi += 1) {
        const ez_id = cg.pool.getIdSlice(extra_zig_range)[zi];
        const lowered = lowerExtraZigMember(cg, cg.astStrText(cg.pool.getStr(ez_id)))?;
        const s = lowered.asSlice();
        let start: usize = 0;
        let i: usize = 0;
        while (i <= s.len) : (i += 1) {
            if (i == s.len || s[i] == '\n') {
                cg.writeln(s[start..i])?;
                start = i + 1;
            }
        }
    }
}

fn emitRefCountIfRequested(cg: *Codegen, meta_r: IdRange): RaiiColError!void {
    const rc_opt = findMetaItem(cg, meta_r, "refCount") orelse findMetaItem(cg, meta_r, "refcount");
    if (rc_m := rc_opt) {
        let deinit_fn: []const u8 = "deinit";
        const ae = metaFirstArgExpr(cg, rc_m);
        if (ae != NO_NODE) {
            switch (cg.pool.getExpr(ae)) {
                .Ident => |id| { deinit_fn = cg.astIdentText(id); },
                else => {},
            }
        }
        let l1 = OwnedBytes.init(cg.alloc);
        l1.appendFmt(
            "const Self = @This(); const RefCount = struct {{ pub fn ref(self: *Self) *Self {{ if (@TypeOf(self.ref_count) == u32) {{ self.ref_count += 1; }} else {{ _ = self.ref_count.ref(); }} return self; }} pub fn deref(self: *Self) void {{ if (@TypeOf(self.ref_count) == u32) {{ if (self.ref_count > 0) {{ self.ref_count -= 1; if (self.ref_count == 0) self.{s}(); }} }} else {{ if (self.ref_count.deref()) self.{s}(); }} }} }};",
            .{ deinit_fn, deinit_fn },
        )?;
        cg.writeln(l1.asSlice())?;
        cg.writeln("pub fn ref(self: *@This()) *@This() { return RefCount.ref(self); }")?;
        cg.writeln("pub fn deref(self: *@This()) void { RefCount.deref(self); }")?;
    }
}

// ============================================================================
// Reflection Tables (`@reflect` classes -> `_get_typeinfo_<Class>()`)
// ============================================================================

pub fn emitReflectionTables(cg: *Codegen): RaiiColError!void {
    let i: usize = 0;
    while (i < cg.class_defs.slotCount()) : (i += 1) {
        if (!cg.class_defs.isOccupied(i)) continue;
        const cls_name = cg.class_defs.keyAt(i);
        if (cg.modular_imported_symbols.contains(cls_name)) continue;
        if (std.mem.eql(u8, cls_name, "TypeInfo")
            || std.mem.eql(u8, cls_name, "FieldInfo")
            || std.mem.eql(u8, cls_name, "MethodInfo")
            || std.mem.eql(u8, cls_name, "Map")
            || std.mem.eql(u8, cls_name, "Set")
            || std.mem.eql(u8, cls_name, "Box")
            || std.mem.eql(u8, cls_name, "Error")
            || std.mem.eql(u8, cls_name, "RegExp"))
        {
            continue;
        }
        const cid = cg.class_defs.get(cls_name) orelse continue;
        const cls = cg.pool.getClass(cid);
        if (!classHasMeta(cg, cls.meta, "reflect")) continue;

        let l1 = OwnedBytes.init(cg.alloc);
        l1.appendFmt("\nvar _typeinfo_{s}: ?*TypeInfo = null;", .{cls_name})?;
        cg.writeln(l1.asSlice())?;
        let l2 = OwnedBytes.init(cg.alloc);
        l2.appendFmt("fn _get_typeinfo_{s}() *const TypeInfo {{", .{cls_name})?;
        cg.writeln(l2.asSlice())?;
        cg.indent();
        let l3 = OwnedBytes.init(cg.alloc);
        l3.appendFmt("if (_typeinfo_{s}) |ti| return ti;", .{cls_name})?;
        cg.writeln(l3.asSlice())?;
        cg.writeln("const alloc = std.heap.page_allocator;")?;
        cg.writeln("const cls_meta = Map._create(alloc) catch unreachable;")?;

        const fids = cg.pool.getIdSlice(cls.fields);
        if (fids.len == 0) {
            cg.writeln("const fields = &[_]FieldInfo{};")?;
        } else {
            let fa = OwnedBytes.init(cg.alloc);
            fa.appendFmt("const fields = alloc.alloc(FieldInfo, {d}) catch unreachable;", .{fids.len})?;
            cg.writeln(fa.asSlice())?;
            let fi: usize = 0;
            while (fi < fids.len) : (fi += 1) {
                const f = cg.pool.getField(fids[fi]);
                const esc_f = escapeZigIdent(cg.alloc, cg.astIdentText(f.ident))?;
                let dt = OwnedBytes.init(cg.alloc);
                typeToDisplayString(cg, f.ty, &dt)?;
                let fm = OwnedBytes.init(cg.alloc);
                fm.appendFmt("const f{d}_meta = Map._create(alloc) catch unreachable;", .{fi})?;
                cg.writeln(fm.asSlice())?;
                let fe = OwnedBytes.init(cg.alloc);
                fe.appendFmt(
                    "fields[{d}] = FieldInfo{{ .name = \"{s}\", .typeName = \"{s}\", .meta = f{d}_meta }};",
                    .{ fi, esc_f.asSlice(), dt.asSlice(), fi },
                )?;
                cg.writeln(fe.asSlice())?;
            }
        }

        cg.writeln("const methods = &[_]MethodInfo{};")?;
        cg.writeln("const ti_ptr = alloc.create(TypeInfo) catch unreachable;")?;
        let ti_l = OwnedBytes.init(cg.alloc);
        ti_l.appendFmt(
            "ti_ptr.* = TypeInfo{{ .name = \"{s}\", .isRef = {s}, .fields = fields, .methods = methods, .meta = cls_meta }};",
            .{ cls_name, if (cls.is_ref) "true" else "false" },
        )?;
        cg.writeln(ti_l.asSlice())?;
        let st_l = OwnedBytes.init(cg.alloc);
        st_l.appendFmt("_typeinfo_{s} = ti_ptr;", .{cls_name})?;
        cg.writeln(st_l.asSlice())?;
        cg.writeln("return ti_ptr;")?;
        cg.dedent();
        cg.writeln("}")?;
    }
}
