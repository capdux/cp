// cpc_cp/src/codegen/decl_enum.cp
// 1:1 lossless port of `cpc/src/codegen/decl_enum.rs` (Enums, Tagged Unions,
// Error Sets, Interfaces, and Trait object-safety / impl-mangling utilities).
// Exports exact cross-module contract signatures:
//   - emitEnumDecl(cg: *Codegen, en_id: EnumDeclId): RaiiColError!void
//   - emitErrorSetDecl(cg: *Codegen, es_id: ErrorSetDeclId): RaiiColError!void

import std from "std";
import { OwnedBytes, ManagedStringMap, RaiiColError } from "cap:col";
import { NO_NODE } from "../span.cp";
import {
    IdRange, EnumDeclId, ErrorSetDeclId, InterfaceId, MethodSig,
    TypeId, TypeNode,
} from "../ast.cp";
import { Codegen } from "./state.cp";
import { mapTypeToOwned, mapTypeToZig } from "./types_map.cp";
import { emitExprToOwned } from "./expr/mod.cp";
import { emitFunctionLogic } from "./actor.cp";
import { lowerExtraZigMember } from "./decl_class.cp";

// ============================================================================
// Trait Object-Safety & Impl Mangling Helpers (Shared with `decl_class.cp`)
// ============================================================================

pub fn typeMentionsSelf(cg: *Codegen, ty_id: TypeId): bool {
    if (ty_id == NO_NODE) return false;
    switch (cg.pool.getType(ty_id)) {
        .Ref => |id| return std.mem.eql(u8, cg.astIdentText(id), "Self"),
        .Optional => |inner| return typeMentionsSelf(cg, inner),
        .ErrorUnion => |inner| return typeMentionsSelf(cg, inner),
        .Array => |inner| return typeMentionsSelf(cg, inner),
        .FixedArray => |fa| return typeMentionsSelf(cg, fa.elem),
        .Set => |inner| return typeMentionsSelf(cg, inner),
        .BorrowType => |bt| return typeMentionsSelf(cg, bt.inner),
        .RawPtr => |rp| return typeMentionsSelf(cg, rp.inner),
        .Shared => |inner| return typeMentionsSelf(cg, inner),
        .Map => |tp| return typeMentionsSelf(cg, tp.key) || typeMentionsSelf(cg, tp.val),
        .Dict => |tp| return typeMentionsSelf(cg, tp.key) || typeMentionsSelf(cg, tp.val),
        .ResultType => |rt| return typeMentionsSelf(cg, rt.ok_ty),
        .Tuple => |ts| {
            const ids = cg.pool.getIdSlice(ts);
            let i: usize = 0;
            while (i < ids.len) : (i += 1) {
                if (typeMentionsSelf(cg, ids[i])) return true;
            }
            return false;
        },
        .Fn => |ft| {
            const pids = cg.pool.getIdSlice(ft.params);
            let i: usize = 0;
            while (i < pids.len) : (i += 1) {
                if (typeMentionsSelf(cg, pids[i])) return true;
            }
            return typeMentionsSelf(cg, ft.ret);
        },
        else => return false,
    }
}

pub fn isTraitMethodObjectSafe(cg: *Codegen, m: MethodSig): bool {
    if (m.is_static || !m.generic_params.isEmpty()) return false;
    if (m.return_type != NO_NODE && typeMentionsSelf(cg, m.return_type)) return false;
    const pids = cg.pool.getIdSlice(m.params);
    let i: usize = 0;
    while (i < pids.len) : (i += 1) {
        const p = cg.pool.getParam(pids[i]);
        const pname = cg.astIdentText(p.ident);
        if (std.mem.eql(u8, pname, "this") || std.mem.eql(u8, pname, "_")) continue;
        if (typeMentionsSelf(cg, p.ty)) return false;
    }
    return true;
}

pub fn appendMangledTypeForImplNs(cg: *Codegen, ty_id: TypeId, out: *OwnedBytes): RaiiColError!void {
    if (ty_id == NO_NODE) {
        out.appendByte('T')?;
        return;
    }
    switch (cg.pool.getType(ty_id)) {
        .I8 => out.appendSlice("i8")?,
        .I16 => out.appendSlice("i16")?,
        .I32 => out.appendSlice("i32")?,
        .I64 => out.appendSlice("i64")?,
        .I128 => out.appendSlice("i128")?,
        .ISize => out.appendSlice("isize")?,
        .U8 => out.appendSlice("u8")?,
        .U16 => out.appendSlice("u16")?,
        .U32 => out.appendSlice("u32")?,
        .U64 => out.appendSlice("u64")?,
        .U128 => out.appendSlice("u128")?,
        .USize => out.appendSlice("usize")?,
        .F32 => out.appendSlice("f32")?,
        .F64 => out.appendSlice("f64")?,
        .Bool => out.appendSlice("bool")?,
        .String => out.appendSlice("string")?,
        .Void => out.appendSlice("void")?,
        .Ref => |id| {
            const sym = cg.astIdentText(id);
            let i: usize = 0;
            while (i < sym.len) : (i += 1) {
                out.appendByte(if (sym[i] == '.') '_' else sym[i])?;
            }
        },
        .Optional => |inner| {
            out.appendSlice("opt_")?;
            appendMangledTypeForImplNs(cg, inner, out)?;
        },
        .Array => |inner| {
            out.appendSlice("slice_")?;
            appendMangledTypeForImplNs(cg, inner, out)?;
        },
        .FixedArray => |fa| {
            out.appendSlice("arr_")?;
            appendMangledTypeForImplNs(cg, fa.elem, out)?;
        },
        .BorrowType => |bt| {
            out.appendSlice("ptr_")?;
            appendMangledTypeForImplNs(cg, bt.inner, out)?;
        },
        .RawPtr => |rp| {
            out.appendSlice("ptr_")?;
            appendMangledTypeForImplNs(cg, rp.inner, out)?;
        },
        .Tuple => |ts| {
            out.appendSlice("tup_")?;
            const ids = cg.pool.getIdSlice(ts);
            let i: usize = 0;
            while (i < ids.len) : (i += 1) {
                if (i > 0) out.appendByte('_')?;
                appendMangledTypeForImplNs(cg, ids[i], out)?;
            }
        },
        else => out.appendByte('T')?,
    }
}

// ============================================================================
// Enum & Tagged Union Emission (`emitEnumDecl`)
// ============================================================================

pub fn emitEnumDecl(cg: *Codegen, en_id: EnumDeclId): RaiiColError!void {
    return emitEnumDeclInner(cg, en_id, false);
}

fn enumHasVariant(cg: *Codegen, vids: []const u32, vname: []const u8): RaiiColError!bool {
    let esc = OwnedBytes.init(cg.alloc);
    esc.appendFmt("@\"{s}\"", .{vname})?;
    let i: usize = 0;
    while (i < vids.len) : (i += 1) {
        const s = cg.astIdentText(cg.pool.getEnumVariant(vids[i]).ident);
        if (std.mem.eql(u8, s, vname) || std.mem.eql(u8, s, esc.asSlice())) return true;
    }
    return false;
}

fn enumHasMethodOrExtra(cg: *Codegen, mids: []const u32, ezids: []const u32, name: []const u8): RaiiColError!bool {
    let i: usize = 0;
    while (i < mids.len) : (i += 1) {
        if (std.mem.eql(u8, cg.astIdentText(cg.pool.getFunc(mids[i]).ident), name)) return true;
    }
    let needle = OwnedBytes.init(cg.alloc);
    needle.appendFmt("fn {s}(", .{name})?;
    let zi: usize = 0;
    while (zi < ezids.len) : (zi += 1) {
        if (std.mem.indexOf(u8, cg.astStrText(cg.pool.getStr(ezids[zi])), needle.asSlice()) != null) {
            return true;
        }
    }
    return false;
}

pub fn emitEnumDeclInner(cg: *Codegen, en_id: EnumDeclId, is_anon: bool): RaiiColError!void {
    const en = cg.pool.getEnum(en_id);
    const ename_buf = OwnedBytes.fromSlice(cg.alloc, cg.astIdentText(en.ident))?;
    const ename = ename_buf.asSlice();
    const vids = cg.pool.getIdSlice(en.variants);
    const mids = cg.pool.getIdSlice(en.methods);
    const ezids = cg.pool.getIdSlice(en.extra_zig);

    let has_payloads = false;
    let has_values = false;
    let vi: usize = 0;
    while (vi < vids.len) : (vi += 1) {
        const v = cg.pool.getEnumVariant(vids[vi]);
        if (v.fields != null || v.tuple_type != NO_NODE || v.from_err != null) has_payloads = true;
        if (v.value != NO_NODE) has_values = true;
    }

    // 1. Plain C-like / tag-typed enum (no payloads)
    if (!has_payloads) {
        let tag_str = OwnedBytes.init(cg.alloc);
        if (en.tag_type != NO_NODE) {
            tag_str.appendByte('(')?;
            mapTypeToZig(cg, en.tag_type, &tag_str)?;
            tag_str.appendByte(')')?;
        } else if (has_values) {
            tag_str.appendSlice("(u32)")?;
        }
        let hdr = OwnedBytes.init(cg.alloc);
        if (is_anon) {
            hdr.appendFmt("enum{s} {{", .{tag_str.asSlice()})?;
        } else {
            hdr.appendFmt("pub const {s} = enum{s} {{", .{ ename, tag_str.asSlice() })?;
        }
        cg.writeln(hdr.asSlice())?;
        cg.indent();

        vi = 0;
        while (vi < vids.len) : (vi += 1) {
            const v = cg.pool.getEnumVariant(vids[vi]);
            let line = OwnedBytes.init(cg.alloc);
            line.appendSlice(cg.astIdentText(v.ident))?;
            if (v.value != NO_NODE) {
                const vc = emitExprToOwned(cg, v.value)?;
                line.appendFmt(" = {s}", .{vc.asSlice()})?;
            }
            line.appendByte(',')?;
            cg.writeln(line.asSlice())?;
        }

        if (!is_anon) {
            const has_from_str = enumHasMethodOrExtra(cg, mids, ezids, "fromString")?
                && !enumHasVariant(cg, vids, "fromString")?;
            if (!enumHasMethodOrExtra(cg, mids, ezids, "get")? && !enumHasVariant(cg, vids, "get")?) {
                if (has_from_str) {
                    cg.writeln("pub fn get(__cp_s: []const u8) ?@This() { return @This().fromString(__cp_s); }")?;
                } else {
                    cg.writeln("pub fn get(__cp_s: []const u8) ?@This() { return std.meta.stringToEnum(@This(), __cp_s); }")?;
                }
            }
            if (!enumHasMethodOrExtra(cg, mids, ezids, "has")? && !enumHasVariant(cg, vids, "has")?) {
                cg.writeln("pub fn has(__cp_s: []const u8) bool { return std.meta.stringToEnum(@This(), __cp_s) != null; }")?;
            }
            if (!enumHasMethodOrExtra(cg, mids, ezids, "fromName")? && !enumHasVariant(cg, vids, "fromName")?) {
                if (has_from_str) {
                    cg.writeln("pub fn fromName(__cp_s: []const u8) ?@This() { return @This().fromString(__cp_s); }")?;
                } else {
                    cg.writeln("pub fn fromName(__cp_s: []const u8) ?@This() { return std.meta.stringToEnum(@This(), __cp_s); }")?;
                }
            }
            if (!enumHasMethodOrExtra(cg, mids, ezids, "name")? && !enumHasVariant(cg, vids, "name")?) {
                cg.writeln("pub fn name(__cp_self: @This()) []const u8 { return @tagName(__cp_self); }")?;
            }
        }

        const owner_name: []const u8 = if (is_anon) "@This()" else ename;
        let emitted_methods = ManagedStringMap<u8>.init(cg.alloc);
        let mi: usize = 0;
        while (mi < en.methods.len) : (mi += 1) {
            const m_id = cg.pool.getIdSlice(en.methods)[mi];
            const m_name = cg.astIdentText(cg.pool.getFunc(m_id).ident);
            if (emitted_methods.contains(m_name)) continue;
            emitted_methods.put(m_name, 1)?;
            emitFunctionLogic(cg, m_id, owner_name)?;
        }
        emitExtraZigLines(cg, en.extra_zig)?;

        cg.dedent();
        cg.writeln(if (is_anon) "}" else "};\n")?;
        return;
    }

    // 2. Tagged Union (ADT enum with tuple/struct payloads or `from` error conversions)
    const enum_tag: []const u8 = if (has_values) "enum(u32)" else "enum";
    let hdr = OwnedBytes.init(cg.alloc);
    hdr.appendFmt("pub const {s} = union({s}) {{", .{ ename, enum_tag })?;
    cg.writeln(hdr.asSlice())?;
    cg.indent();

    vi = 0;
    while (vi < vids.len) : (vi += 1) {
        const v = cg.pool.getEnumVariant(vids[vi]);
        let line = OwnedBytes.init(cg.alloc);
        line.appendSlice(cg.astIdentText(v.ident))?;
        if (v.value != NO_NODE) {
            const vc = emitExprToOwned(cg, v.value)?;
            line.appendFmt(" = {s}", .{vc.asSlice()})?;
        }
        if (v.tuple_type != NO_NODE) {
            const tty = mapTypeToOwned(cg, v.tuple_type)?;
            line.appendFmt(": {s},", .{tty.asSlice()})?;
            cg.writeln(line.asSlice())?;
        } else if (fr := v.fields) {
            line.appendSlice(": struct {")?;
            cg.writeln(line.asSlice())?;
            cg.indent();
            const fids = cg.pool.getIdSlice(fr);
            let fi: usize = 0;
            while (fi < fids.len) : (fi += 1) {
                const fld = cg.pool.getField(fids[fi]);
                const fty = mapTypeToOwned(cg, fld.ty)?;
                let fl = OwnedBytes.init(cg.alloc);
                fl.appendFmt("{s}: {s},", .{ cg.astIdentText(fld.ident), fty.asSlice() })?;
                cg.writeln(fl.asSlice())?;
            }
            cg.dedent();
            cg.writeln("},")?;
        } else {
            line.appendByte(',')?;
            cg.writeln(line.asSlice())?;
        }
    }

    // Emit `__from` error conversion dispatcher when variants declare `from(ErrType)`
    let from_count: usize = 0;
    vi = 0;
    while (vi < vids.len) : (vi += 1) {
        if (cg.pool.getEnumVariant(vids[vi]).from_err != null) from_count += 1;
    }
    if (from_count > 0) {
        let fh = OwnedBytes.init(cg.alloc);
        fh.appendFmt("pub fn __from(v: anytype) {s} {{", .{ename})?;
        cg.writeln(fh.asSlice())?;
        cg.indent();
        cg.writeln("const V = @TypeOf(v);")?;
        let emitted_idx: usize = 0;
        vi = 0;
        while (vi < vids.len) : (vi += 1) {
            const v = cg.pool.getEnumVariant(vids[vi]);
            if (src_err := v.from_err) {
                const prefix: []const u8 = if (emitted_idx == 0) "if" else "else if";
                let fl = OwnedBytes.init(cg.alloc);
                fl.appendFmt(
                    "{s} (comptime V == {s}) {{ return {s}{{ .{s} = v }}; }}",
                    .{ prefix, cg.astIdentText(src_err), ename, cg.astIdentText(v.ident) },
                )?;
                cg.writeln(fl.asSlice())?;
                emitted_idx += 1;
            }
        }
        cg.writeln("else { @compileError(\"Unsupported error conversion\"); }")?;
        cg.dedent();
        cg.writeln("}")?;
    }

    if (!enumHasMethodOrExtra(cg, mids, ezids, "has")? && !enumHasVariant(cg, vids, "has")?) {
        cg.writeln("pub fn has(s: []const u8) bool { if (comptime @typeInfo(@This()).@\"union\".tag_type) |TagType| { return std.meta.stringToEnum(TagType, s) != null; } return false; }")?;
    }
    if (!enumHasMethodOrExtra(cg, mids, ezids, "name")? && !enumHasVariant(cg, vids, "name")?) {
        cg.writeln("pub fn name(self: @This()) []const u8 { return @tagName(self); }")?;
    }

    let emitted_methods = ManagedStringMap<u8>.init(cg.alloc);
    let mi: usize = 0;
    while (mi < en.methods.len) : (mi += 1) {
        const m_id = cg.pool.getIdSlice(en.methods)[mi];
        const m_name = cg.astIdentText(cg.pool.getFunc(m_id).ident);
        if (emitted_methods.contains(m_name)) continue;
        emitted_methods.put(m_name, 1)?;
        emitFunctionLogic(cg, m_id, ename)?;
    }
    emitExtraZigLines(cg, en.extra_zig)?;

    cg.dedent();
    cg.writeln("};\n")?;
}

fn emitExtraZigLines(cg: *Codegen, extra_zig_range: IdRange): RaiiColError!void {
    let zi: usize = 0;
    while (zi < extra_zig_range.len) : (zi += 1) {
        const ez_id = cg.pool.getIdSlice(extra_zig_range)[zi];
        cg.writeln("")?;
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

// ============================================================================
// Error Set & Interface Declarations (`emitErrorSetDecl`, `emitInterfaceDecl`)
// ============================================================================

pub fn emitErrorSetDecl(cg: *Codegen, es_id: ErrorSetDeclId): RaiiColError!void {
    const es = cg.pool.getErrorSet(es_id);
    const name = cg.astIdentText(es.ident);
    let hdr = OwnedBytes.init(cg.alloc);
    hdr.appendFmt("pub const {s} = error{{", .{name})?;
    cg.writeln(hdr.asSlice())?;
    cg.indent();
    const vids = cg.pool.getIdSlice(es.variants);
    let i: usize = 0;
    while (i < vids.len) : (i += 1) {
        let vl = OwnedBytes.init(cg.alloc);
        vl.appendFmt("{s},", .{cg.astIdentText(cg.pool.getIdent(vids[i]))})?;
        cg.writeln(vl.asSlice())?;
    }
    cg.dedent();
    const uids = cg.pool.getIdSlice(es.unions);
    if (uids.len == 0) {
        cg.writeln("};\n")?;
    } else {
        let tail = OwnedBytes.init(cg.alloc);
        tail.appendByte('}')?;
        let ui: usize = 0;
        while (ui < uids.len) : (ui += 1) {
            tail.appendSlice(" || ")?;
            tail.appendSlice(cg.astStrText(cg.pool.getStr(uids[ui])))?;
        }
        tail.appendSlice(";\n")?;
        cg.writeln(tail.asSlice())?;
    }
}

pub fn emitInterfaceDecl(cg: *Codegen, iface_id: InterfaceId): RaiiColError!void {
    const iface = cg.pool.getInterface(iface_id);
    let hdr = OwnedBytes.init(cg.alloc);
    hdr.appendFmt(
        "const {s} = struct {{ ptr: *anyopaque, vtable: *const @This().VTable, const VTable = struct {{",
        .{cg.astIdentText(iface.ident)},
    )?;
    cg.writeln(hdr.asSlice())?;
    cg.indent();
    const mids = cg.pool.getIdSlice(iface.methods);
    let mi: usize = 0;
    while (mi < mids.len) : (mi += 1) {
        const m = cg.pool.getMethodSig(mids[mi]);
        let p_str = OwnedBytes.fromSlice(cg.alloc, "ptr: *anyopaque")?;
        const pids = cg.pool.getIdSlice(m.params);
        let pi: usize = 0;
        while (pi < pids.len) : (pi += 1) {
            p_str.appendSlice(", ")?;
            mapTypeToZig(cg, cg.pool.getParam(pids[pi]).ty, &p_str)?;
        }
        const ret = if (m.return_type != NO_NODE)
            mapTypeToOwned(cg, m.return_type)?
        else
            OwnedBytes.fromSlice(cg.alloc, "void")?;
        let line = OwnedBytes.init(cg.alloc);
        if (ret.len > 0 && ret.asSlice()[0] == '!') {
            line.appendFmt("{s}: *const fn({s}) anyerror{s},", .{ cg.astIdentText(m.ident), p_str.asSlice(), ret.asSlice() })?;
        } else {
            line.appendFmt("{s}: *const fn({s}) {s},", .{ cg.astIdentText(m.ident), p_str.asSlice(), ret.asSlice() })?;
        }
        cg.writeln(line.asSlice())?;
    }
    cg.dedent();
    cg.writeln("}; };\n")?;
}
