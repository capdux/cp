// cpc_cp/src/dcp.cp
// 1:1 lossless port of cpc/src/dcp.rs:
// Public `.d.cp` type declaration emitter over `AstPool` + `Module`.

import std from "std";
import { OwnedBytes, ManagedStringMap, RaiiColError } from "cap:col";
import { NO_NODE } from "./span.cp";
import {
    IdRange,
    Module, DeclId, FuncId, ImportStmtId, ExportStmtId, TypeId,
    ErrorType, ArraySize
} from "./ast.cp";
import { AstPool } from "./ast_pool.cp";

pub fn declName(pool: &AstPool, source: []const u8, decl_id: DeclId): ([]const u8)? {
    if (decl_id == NO_NODE) return null;
    switch (pool.getDecl(decl_id)) {
        .Func fid => { return pool.identText(source, pool.getFunc(fid).ident); },
        .Class cid => { return pool.identText(source, pool.getClass(cid).ident); },
        .Trait tid => { return pool.identText(source, pool.getTrait(tid).ident); },
        .Interface ifid => { return pool.identText(source, pool.getInterface(ifid).ident); },
        .Enum eid => { return pool.identText(source, pool.getEnum(eid).ident); },
        .ErrorSet esid => { return pool.identText(source, pool.getErrorSet(esid).ident); },
        .TypeAlias taid => { return pool.identText(source, pool.getTypeAlias(taid).ident); },
        else => { return null; },
    }
}

/// Emits `.d.cp` public type declaration files from an Indexed Arena `Module` + `AstPool`.
pub struct DcpEmitter {
    pub alloc: std.mem.Allocator,
    pub output: OwnedBytes,
    pub visited: ManagedStringMap<bool>,

    pub static fn init(alloc: std.mem.Allocator): DcpEmitter {
        return DcpEmitter{
            alloc: alloc,
            output: OwnedBytes.init(alloc),
            visited: ManagedStringMap<bool>.init(alloc),
        };
    }

    ~init() {
        _.output.~init();
        _.visited.~init();
    }

    pub fn asSlice(): []const u8 {
        return _.output.asSlice();
    }

    pub fn emitModule(*_, pool: &AstPool, source: []const u8, module: Module): RaiiColError![]const u8 {
        _.output.appendSlice("// Type definitions for CP\n\n")?;
        _.emitModuleItems(pool, source, module, null)?;
        return _.output.asSlice();
    }

    pub fn emitModuleWithFilter(
        *_,
        pool: &AstPool,
        source: []const u8,
        module: Module,
        filter: (&ManagedStringMap<bool>)?,
    ): RaiiColError![]const u8 {
        _.output.appendSlice("// Type definitions for CP\n\n")?;
        _.emitModuleItems(pool, source, module, filter)?;
        return _.output.asSlice();
    }

    pub fn emitModuleItems(
        *_,
        pool: &AstPool,
        source: []const u8,
        module: Module,
        filter: (&ManagedStringMap<bool>)?,
    ): RaiiColError!void {
        const ids = pool.getIdSlice(module.body);
        let i: usize = 0;
        while (i < ids.len) : (i += 1) {
            const item = pool.getItem(ids[i]);
            switch (item) {
                .Decl did => {
                    if (allowed := filter) {
                        if (name := declName(pool, source, did)) {
                            if (!allowed.contains(name)) continue;
                        } else {
                            continue;
                        }
                    }
                    _.emitDecl(pool, source, did)?;
                },
                .Import iid => {
                    if (filter == null) {
                        _.emitImport(pool, source, iid)?;
                    }
                },
                .Export eid => {
                    _.emitExportVerbatim(pool, source, eid)?;
                },
                else => {},
            }
        }
    }

    /// Emits a re-export declaration verbatim (fallback when child module is not flattened).
    pub fn emitExportVerbatim(*_, pool: &AstPool, source: []const u8, export_id: ExportStmtId): RaiiColError!void {
        if (export_id == NO_NODE) return;
        const exp = pool.getExport(export_id);
        const sids = pool.getIdSlice(exp.specifiers);
        if (sids.len == 0) {
            if (sref := exp.source) {
                _.output.appendFmt("export * from \"{s}\";\n", .{pool.strSlice(source, sref)})?;
            }
            return;
        }
        _.output.appendSlice("export { ")?;
        let i: usize = 0;
        while (i < sids.len) : (i += 1) {
            const sp = pool.getExportSpec(sids[i]);
            const local = pool.identText(source, sp.local);
            const exported = pool.identText(source, sp.exported);
            if (!std.mem.eql(u8, local, exported)) {
                _.output.appendFmt("{s} as {s}", .{ local, exported })?;
            } else {
                _.output.appendSlice(exported)?;
            }
            if (i + 1 < sids.len) {
                _.output.appendSlice(", ")?;
            }
        }
        if (sref := exp.source) {
            _.output.appendFmt(" }} from \"{s}\";\n", .{pool.strSlice(source, sref)})?;
        } else {
            _.output.appendSlice(" };\n")?;
        }
    }

    /// Flattens a pre-parsed child module for a re-export statement, honoring `visited` cycle guard
    /// and optional parent/specifier filtering (decoupled from parser until CLI integration).
    pub fn emitFlattenedChildModule(
        *_,
        canonical_path: []const u8,
        child_pool: &AstPool,
        child_source: []const u8,
        child_module: Module,
        parent_pool: &AstPool,
        parent_source: []const u8,
        export_id: ExportStmtId,
        parent_filter: (&ManagedStringMap<bool>)?,
    ): RaiiColError!void {
        if (_.visited.contains(canonical_path)) return;
        _.visited.put(canonical_path, true)?;

        const exp = parent_pool.getExport(export_id);
        const sids = parent_pool.getIdSlice(exp.specifiers);
        if (sids.len == 0) {
            _.emitModuleItems(child_pool, child_source, child_module, parent_filter)?;
            return;
        }

        let child_filter = ManagedStringMap<bool>.init(_.alloc);
        let i: usize = 0;
        while (i < sids.len) : (i += 1) {
            const sp = parent_pool.getExportSpec(sids[i]);
            const exp_name = parent_pool.identText(parent_source, sp.exported);
            if (pf := parent_filter) {
                if (!pf.contains(exp_name)) continue;
            }
            const local_name = parent_pool.identText(parent_source, sp.local);
            child_filter.put(local_name, true)?;
        }
        _.emitModuleItems(child_pool, child_source, child_module, &child_filter)?;
    }

    fn emitImport(*_, pool: &AstPool, source: []const u8, import_id: ImportStmtId): RaiiColError!void {
        if (import_id == NO_NODE) return;
        const imp = pool.getImport(import_id);
        const sids = pool.getIdSlice(imp.specifiers);
        _.output.appendSlice("import { ")?;
        let i: usize = 0;
        while (i < sids.len) : (i += 1) {
            const spec = pool.getImportSpec(sids[i]);
            const imported = pool.identText(source, spec.imported);
            const local = pool.identText(source, spec.local);
            if (!std.mem.eql(u8, imported, local)) {
                _.output.appendFmt("{s} as {s}", .{ imported, local })?;
            } else {
                _.output.appendSlice(local)?;
            }
            if (i + 1 < sids.len) {
                _.output.appendSlice(", ")?;
            }
        }
        _.output.appendFmt(" }} from \"{s}\";\n", .{pool.strSlice(source, imp.source)})?;
    }

    fn emitDecl(*_, pool: &AstPool, source: []const u8, decl_id: DeclId): RaiiColError!void {
        if (decl_id == NO_NODE) return;
        switch (pool.getDecl(decl_id)) {
            .Func fid => {
                const f = pool.getFunc(fid);
                if (!std.mem.eql(u8, pool.identText(source, f.ident), "main")) {
                    _.output.appendSlice("export ")?;
                    _.emitFunction(pool, source, fid)?;
                }
            },
            .Class cid => {
                const c = pool.getClass(cid);
                const kw = if (c.is_union) "union" else "class";
                _.output.appendFmt("export {s} {s} ", .{ kw, pool.identText(source, c.ident) })?;
                const imps = pool.getIdSlice(c.implements);
                if (imps.len > 0) {
                    _.output.appendSlice("implements ")?;
                    let i: usize = 0;
                    while (i < imps.len) : (i += 1) {
                        _.output.appendSlice(pool.identText(source, pool.getIdent(imps[i])))?;
                        if (i + 1 < imps.len) _.output.appendSlice(", ")?;
                    }
                    _.output.appendByte(' ')?;
                }
                _.output.appendSlice("{\n")?;
                const fids = pool.getIdSlice(c.fields);
                let fi: usize = 0;
                while (fi < fids.len) : (fi += 1) {
                    const fld = pool.getField(fids[fi]);
                    _.output.appendFmt("    {s}: ", .{pool.identText(source, fld.ident)})?;
                    _.appendType(pool, source, fld.ty)?;
                    _.output.appendSlice(",\n")?;
                }
                const mids = pool.getIdSlice(c.methods);
                let mi: usize = 0;
                while (mi < mids.len) : (mi += 1) {
                    _.output.appendSlice("    ")?;
                    _.emitFunction(pool, source, mids[mi])?;
                }
                _.output.appendSlice("}\n\n")?;
            },
            .Trait tid => {
                const t = pool.getTrait(tid);
                _.output.appendFmt("export trait {s} {{\n", .{pool.identText(source, t.ident)})?;
                _.emitMethodSigs(pool, source, t.methods)?;
                _.output.appendSlice("}\n\n")?;
            },
            .Interface ifid => {
                const iface = pool.getInterface(ifid);
                _.output.appendFmt("export interface {s} {{\n", .{pool.identText(source, iface.ident)})?;
                _.emitMethodSigs(pool, source, iface.methods)?;
                _.output.appendSlice("}\n\n")?;
            },
            .Enum eid => {
                const e = pool.getEnum(eid);
                _.output.appendFmt("export enum {s} {{\n", .{pool.identText(source, e.ident)})?;
                const vids = pool.getIdSlice(e.variants);
                let i: usize = 0;
                while (i < vids.len) : (i += 1) {
                    const v = pool.getEnumVariant(vids[i]);
                    _.output.appendFmt("    {s}", .{pool.identText(source, v.ident)})?;
                    if (v.value != NO_NODE) {
                        switch (pool.getExpr(v.value)) {
                            .Lit lit => {
                                switch (lit) {
                                    .Int n => { _.output.appendFmt(" = {d}", .{n})?; },
                                    else => {},
                                }
                            },
                            else => {},
                        }
                    }
                    if (flds := v.fields) {
                        const fids = pool.getIdSlice(flds);
                        _.output.appendSlice(" { ")?;
                        let j: usize = 0;
                        while (j < fids.len) : (j += 1) {
                            const fld = pool.getField(fids[j]);
                            _.output.appendFmt("{s}: ", .{pool.identText(source, fld.ident)})?;
                            _.appendType(pool, source, fld.ty)?;
                            if (j + 1 < fids.len) _.output.appendSlice(", ")?;
                        }
                        _.output.appendSlice(" }")?;
                    }
                    if (i + 1 < vids.len) {
                        _.output.appendSlice(",\n")?;
                    } else {
                        _.output.appendByte('\n')?;
                    }
                }
                _.output.appendSlice("}\n\n")?;
            },
            .ErrorSet esid => {
                const es = pool.getErrorSet(esid);
                _.output.appendFmt("export error {s} {{ ", .{pool.identText(source, es.ident)})?;
                const vids = pool.getIdSlice(es.variants);
                let i: usize = 0;
                while (i < vids.len) : (i += 1) {
                    _.output.appendSlice(pool.identText(source, pool.getIdent(vids[i])))?;
                    if (i + 1 < vids.len) _.output.appendSlice(", ")?;
                }
                _.output.appendSlice(" }\n\n")?;
            },
            .Meta mdid => {
                const md = pool.getMetaDef(mdid);
                _.output.appendFmt("export meta {s}(", .{pool.identText(source, md.ident)})?;
                const pids = pool.getIdSlice(md.params);
                let i: usize = 0;
                while (i < pids.len) : (i += 1) {
                    const p = pool.getMetaParam(pids[i]);
                    _.output.appendFmt("{s}: ", .{pool.identText(source, p.ident)})?;
                    _.appendType(pool, source, p.ty)?;
                    if (i + 1 < pids.len) _.output.appendSlice(", ")?;
                }
                _.output.appendSlice(");\n\n")?;
            },
            .Dec ddid => {
                const dd = pool.getDecDef(ddid);
                _.output.appendFmt("export dec {s}(", .{pool.identText(source, dd.ident)})?;
                _.emitSimpleParams(pool, source, dd.params)?;
                _.output.appendSlice(");\n\n")?;
            },
            .Macro macid => {
                const mac = pool.getMacroDef(macid);
                _.output.appendFmt("export macro {s}(", .{pool.identText(source, mac.ident)})?;
                _.emitSimpleParams(pool, source, mac.params)?;
                _.output.appendSlice(");\n\n")?;
            },
            else => {},
        }
    }

    fn emitMethodSigs(*_, pool: &AstPool, source: []const u8, methods: IdRange): RaiiColError!void {
        const mids = pool.getIdSlice(methods);
        let i: usize = 0;
        while (i < mids.len) : (i += 1) {
            const m = pool.getMethodSig(mids[i]);
            _.output.appendFmt("    fn {s}(", .{pool.identText(source, m.ident)})?;
            _.emitParams(pool, source, m.params)?;
            _.output.appendByte(')')?;
            if (m.return_type != NO_NODE) {
                _.output.appendSlice(": ")?;
                _.appendType(pool, source, m.return_type)?;
            }
            _.output.appendSlice(";\n")?;
        }
    }

    fn emitSimpleParams(*_, pool: &AstPool, source: []const u8, params: IdRange): RaiiColError!void {
        const pids = pool.getIdSlice(params);
        let i: usize = 0;
        while (i < pids.len) : (i += 1) {
            const p = pool.getParam(pids[i]);
            _.output.appendFmt("{s}: ", .{pool.identText(source, p.ident)})?;
            _.appendType(pool, source, p.ty)?;
            if (i + 1 < pids.len) _.output.appendSlice(", ")?;
        }
    }

    fn emitFunction(*_, pool: &AstPool, source: []const u8, func_id: FuncId): RaiiColError!void {
        const f = pool.getFunc(func_id);
        if (f.is_async) _.output.appendSlice("async ")?;
        _.output.appendFmt("fn {s}(", .{pool.identText(source, f.ident)})?;
        _.emitParams(pool, source, f.params)?;
        _.output.appendByte(')')?;
        if (f.return_type != NO_NODE) {
            _.output.appendSlice(": ")?;
            _.appendType(pool, source, f.return_type)?;
        }
        _.output.appendSlice(";\n")?;
    }

    fn emitParams(*_, pool: &AstPool, source: []const u8, params: IdRange): RaiiColError!void {
        const pids = pool.getIdSlice(params);
        let i: usize = 0;
        while (i < pids.len) : (i += 1) {
            const p = pool.getParam(pids[i]);
            if (p.is_comptime) _.output.appendSlice("comptime ")?;
            if (p.is_noalias) _.output.appendSlice("noalias ")?;
            _.output.appendFmt("{s}: ", .{pool.identText(source, p.ident)})?;
            _.appendType(pool, source, p.ty)?;
            if (i + 1 < pids.len) _.output.appendSlice(", ")?;
        }
    }

    pub fn appendType(*_, pool: &AstPool, source: []const u8, ty_id: TypeId): RaiiColError!void {
        if (ty_id == NO_NODE) {
            _.output.appendSlice("unknown")?;
            return;
        }
        switch (pool.getType(ty_id)) {
            .U8 => { _.output.appendSlice("u8")?; },
            .I8 => { _.output.appendSlice("i8")?; },
            .U16 => { _.output.appendSlice("u16")?; },
            .I16 => { _.output.appendSlice("i16")?; },
            .I32 => { _.output.appendSlice("i32")?; },
            .U32 => { _.output.appendSlice("u32")?; },
            .I64 => { _.output.appendSlice("i64")?; },
            .U64 => { _.output.appendSlice("u64")?; },
            .I128 => { _.output.appendSlice("i128")?; },
            .U128 => { _.output.appendSlice("u128")?; },
            .ISize => { _.output.appendSlice("isize")?; },
            .USize => { _.output.appendSlice("usize")?; },
            .F32 => { _.output.appendSlice("f32")?; },
            .F64 => { _.output.appendSlice("f64")?; },
            .Bool => { _.output.appendSlice("bool")?; },
            .String => { _.output.appendSlice("string")?; },
            .Void => { _.output.appendSlice("void")?; },
            .Any => { _.output.appendSlice("auto")?; },
            .Auto => { _.output.appendSlice("auto")?; },
            .PID => { _.output.appendSlice("PID")?; },
            .Unknown => { _.output.appendSlice("unknown")?; },
            .CStr => { _.output.appendSlice("cstr")?; },
            .Aligned al => {
                _.output.appendSlice(pool.strSlice(source, al.qual))?;
                _.appendType(pool, source, al.inner)?;
            },
            .Array inner => {
                _.output.appendSlice("[]")?;
                _.appendType(pool, source, inner)?;
            },
            .FixedArray fa => {
                _.output.appendByte('[')?;
                switch (fa.size) {
                    .Literal n => { _.output.appendFmt("{d}", .{n})?; },
                    .Ident id => { _.output.appendSlice(pool.identText(source, id))?; },
                    .Expr sref => { _.output.appendSlice(pool.strSlice(source, sref))?; },
                }
                _.output.appendByte(']')?;
                _.appendType(pool, source, fa.elem)?;
            },
            .Map mp => {
                _.output.appendSlice("Map<")?;
                _.appendType(pool, source, mp.key)?;
                _.output.appendSlice(", ")?;
                _.appendType(pool, source, mp.val)?;
                _.output.appendByte('>')?;
            },
            .Dict dp => {
                _.output.appendSlice("Dict<")?;
                _.appendType(pool, source, dp.key)?;
                _.output.appendSlice(", ")?;
                _.appendType(pool, source, dp.val)?;
                _.output.appendByte('>')?;
            },
            .Set inner => {
                _.output.appendSlice("Set<")?;
                _.appendType(pool, source, inner)?;
                _.output.appendByte('>')?;
            },
            .Tuple elems => {
                _.output.appendByte('[')?;
                const ids = pool.getIdSlice(elems);
                let i: usize = 0;
                while (i < ids.len) : (i += 1) {
                    _.appendType(pool, source, ids[i])?;
                    if (i + 1 < ids.len) _.output.appendSlice(", ")?;
                }
                _.output.appendByte(']')?;
            },
            .Object fields => {
                _.output.appendSlice("{ ")?;
                const fids = pool.getIdSlice(fields);
                let i: usize = 0;
                while (i < fids.len) : (i += 1) {
                    const fld = pool.getField(fids[i]);
                    _.output.appendFmt("{s}: ", .{pool.identText(source, fld.ident)})?;
                    _.appendType(pool, source, fld.ty)?;
                    if (i + 1 < fids.len) _.output.appendSlice(", ")?;
                }
                _.output.appendSlice(" }")?;
            },
            .Ref id => { _.output.appendSlice(pool.identText(source, id))?; },
            .Fn ft => {
                _.output.appendByte('(')?;
                const pids = pool.getIdSlice(ft.params);
                let i: usize = 0;
                while (i < pids.len) : (i += 1) {
                    _.appendType(pool, source, pids[i])?;
                    if (i + 1 < pids.len) _.output.appendSlice(", ")?;
                }
                _.output.appendSlice(") => ")?;
                _.appendType(pool, source, ft.ret)?;
            },
            .ErrorUnion inner => {
                _.output.appendByte('!')?;
                _.appendType(pool, source, inner)?;
            },
            .Optional inner => {
                let wrap = false;
                if (inner != NO_NODE) {
                    switch (pool.getType(inner)) {
                        .Array => { wrap = true; },
                        .BorrowType => { wrap = true; },
                        .Fn => { wrap = true; },
                        else => {},
                    }
                }
                if (wrap) _.output.appendByte('(')?;
                _.appendType(pool, source, inner)?;
                if (wrap) _.output.appendByte(')')?;
                _.output.appendByte('?')?;
            },
            .BorrowType bt => {
                _.output.appendByte('&')?;
                const lts = pool.getIdSlice(bt.lifetimes);
                if (lts.len == 1) {
                    _.output.appendSlice(pool.strSlice(source, pool.getStr(lts[0])))?;
                    _.output.appendByte(' ')?;
                } else if (lts.len > 1) {
                    _.output.appendByte('(')?;
                    let i: usize = 0;
                    while (i < lts.len) : (i += 1) {
                        _.output.appendSlice(pool.strSlice(source, pool.getStr(lts[i])))?;
                        if (i + 1 < lts.len) _.output.appendSlice(" | ")?;
                    }
                    _.output.appendSlice(") ")?;
                }
                if (bt.is_mut) _.output.appendSlice("mut ")?;
                _.appendType(pool, source, bt.inner)?;
            },
            .Shared inner => {
                _.output.appendSlice("Shared<")?;
                _.appendType(pool, source, inner)?;
                _.output.appendByte('>')?;
            },
            .ResultType rt => {
                _.appendType(pool, source, rt.ok_ty)?;
                _.output.appendSlice(" ! ")?;
                _.appendErrorType(pool, source, rt.err_ty)?;
            },
            .BoxDyn id => {
                _.output.appendFmt("Box<dyn {s}>", .{pool.identText(source, id)})?;
            },
            .BareDyn id => {
                _.output.appendFmt("dyn {s}", .{pool.identText(source, id)})?;
            },
            .RawPtr rp => {
                let d: usize = 0;
                while (d < rp.depth) : (d += 1) {
                    _.output.appendByte('*')?;
                }
                _.appendType(pool, source, rp.inner)?;
                _.output.appendByte('!')?;
            },
            .ManyRawPtr inner => {
                _.output.appendSlice("[*]")?;
                _.appendType(pool, source, inner)?;
                _.output.appendByte('!')?;
            },
            .CPtr inner => {
                _.output.appendSlice("[*c]")?;
                _.appendType(pool, source, inner)?;
                _.output.appendByte('!')?;
            },
            .SentinelPtr sp => {
                _.output.appendFmt("[*:{s}]", .{pool.strSlice(source, sp.sentinel)})?;
                _.appendType(pool, source, sp.inner)?;
                _.output.appendByte('!')?;
            },
            .SentinelSlice ss => {
                _.output.appendFmt("[:{s}]", .{pool.strSlice(source, ss.sentinel)})?;
                _.appendType(pool, source, ss.inner)?;
            },
            .CFn ft => {
                _.output.appendSlice("@c fn(")?;
                const pids = pool.getIdSlice(ft.params);
                let i: usize = 0;
                while (i < pids.len) : (i += 1) {
                    _.appendType(pool, source, pids[i])?;
                    if (i + 1 < pids.len) _.output.appendSlice(", ")?;
                }
                _.output.appendSlice("): ")?;
                _.appendType(pool, source, ft.ret)?;
            },
            .Conditional ct => {
                _.output.appendSlice("@if (...) ")?;
                _.appendType(pool, source, ct.then_ty)?;
                _.output.appendSlice(" else ")?;
                _.appendType(pool, source, ct.else_ty)?;
            },
        }
    }

    fn appendErrorType(*_, pool: &AstPool, source: []const u8, err_ty: ErrorType): RaiiColError!void {
        switch (err_ty) {
            .Named id => { _.output.appendSlice(pool.identText(source, id))?; },
            .Union ids => {
                const slice = pool.getIdSlice(ids);
                let i: usize = 0;
                while (i < slice.len) : (i += 1) {
                    _.output.appendSlice(pool.identText(source, pool.getIdent(slice[i])))?;
                    if (i + 1 < slice.len) _.output.appendSlice(" | ")?;
                }
            },
            .AnonSet ids => {
                _.output.appendSlice("{ ")?;
                const slice = pool.getIdSlice(ids);
                let i: usize = 0;
                while (i < slice.len) : (i += 1) {
                    _.output.appendSlice(pool.identText(source, pool.getIdent(slice[i])))?;
                    if (i + 1 < slice.len) _.output.appendSlice(", ")?;
                }
                _.output.appendSlice(" }")?;
            },
            .BoxDyn id => {
                _.output.appendFmt("Box<dyn {s}>", .{pool.identText(source, id)})?;
            },
            .DefaultError => { _.output.appendSlice("Err")?; },
            .AnyErr => { _.output.appendSlice("AnyErr")?; },
        }
    }
}
