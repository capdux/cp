// cpc_cp/src/ast_dump.cp
// Deterministic human-readable AST tree dumper for debugging and Shadow Diff comparison.
// Covers 100% of ModuleItem, Decl, Stmt, Expr, TypeNode, and Pattern variants in ast.cp.

import std from "std";
import { OwnedBytes, RaiiColError } from "cap:col";
import { NO_NODE } from "./span.cp";
import {
    IdRange,
    ModuleItemId, ImportStmtId, ExportStmtId, DeclId, FuncId, ClassId,
    TraitDeclId, ImplDeclId, EnumDeclId, FuzzDeclId,
    StmtId, PatternId, TypeId, ExprId, MatchExprId, SpawnExprId,
    Module, BlockStmt, VarDeclKind, DestructureMode, RangeBound, Lit,
    ErrorType, binaryOpSymbol
} from "./ast.cp";
import { AstPool } from "./ast_pool.cp";

/// Dumps a complete Module AST into a deterministic, indented UTF-8 text tree.
pub fn dumpModule(
    alloc: std.mem.Allocator,
    pool: &AstPool,
    source: []const u8,
    module: Module,
): RaiiColError!OwnedBytes {
    let out = OwnedBytes.init(alloc);
    out.appendFmt("Module [{}..{}]\n", .{ module.span.start, module.span.end })?;
    const item_ids = pool.getIdSlice(module.body);
    let i: usize = 0;
    while (i < item_ids.len) : (i += 1) {
        dumpModuleItem(*out, pool, source, 1, item_ids[i])?;
    }
    return out;
}

/// Dumps a single Expr subtree into an OwnedBytes buffer.
pub fn dumpExprTree(
    alloc: std.mem.Allocator,
    pool: &AstPool,
    source: []const u8,
    expr_id: ExprId,
): RaiiColError!OwnedBytes {
    let out = OwnedBytes.init(alloc);
    dumpExpr(*out, pool, source, 0, expr_id)?;
    return out;
}

fn writeIndent(out: *OwnedBytes, level: u32): RaiiColError!void {
    let i: u32 = 0;
    while (i < level) : (i += 1) {
        out.appendSlice("  ")?;
    }
}

fn writeLine(out: *OwnedBytes, level: u32, text: []const u8): RaiiColError!void {
    writeIndent(out, level)?;
    out.appendSlice(text)?;
    out.appendByte('\n')?;
}

fn writeQuoted(out: *OwnedBytes, s: []const u8): RaiiColError!void {
    out.appendByte('"')?;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const ch = s[i];
        if (ch == '"') {
            out.appendSlice("\\\"")?;
        } else if (ch == '\\') {
            out.appendSlice("\\\\")?;
        } else if (ch == '\n') {
            out.appendSlice("\\n")?;
        } else if (ch == '\r') {
            out.appendSlice("\\r")?;
        } else if (ch == '\t') {
            out.appendSlice("\\t")?;
        } else {
            out.appendByte(ch)?;
        }
    }
    out.appendByte('"')?;
}

fn dumpExprList(
    out: *OwnedBytes,
    pool: &AstPool,
    source: []const u8,
    indent: u32,
    range: IdRange,
): RaiiColError!void {
    const ids = pool.getIdSlice(range);
    let i: usize = 0;
    while (i < ids.len) : (i += 1) {
        dumpExpr(out, pool, source, indent, ids[i])?;
    }
}

fn dumpUnaryExpr(
    out: *OwnedBytes,
    pool: &AstPool,
    source: []const u8,
    indent: u32,
    label: []const u8,
    sub: ExprId,
): RaiiColError!void {
    writeLine(out, indent, label)?;
    dumpExpr(out, pool, source, indent + 1, sub)?;
}

fn dumpPairExpr(
    out: *OwnedBytes,
    pool: &AstPool,
    source: []const u8,
    indent: u32,
    label: []const u8,
    a: ExprId,
    b: ExprId,
): RaiiColError!void {
    writeLine(out, indent, label)?;
    dumpExpr(out, pool, source, indent + 1, a)?;
    dumpExpr(out, pool, source, indent + 1, b)?;
}

fn dumpNamedBlock(
    out: *OwnedBytes,
    pool: &AstPool,
    source: []const u8,
    indent: u32,
    label: []const u8,
    blk: BlockStmt,
): RaiiColError!void {
    writeLine(out, indent, label)?;
    dumpBlock(out, pool, source, indent + 1, blk)?;
}

fn dumpModuleItem(
    out: *OwnedBytes,
    pool: &AstPool,
    source: []const u8,
    indent: u32,
    item_id: ModuleItemId,
): RaiiColError!void {
    if (item_id == NO_NODE) return;
    const item = pool.getItem(item_id);
    switch (item) {
        .Decl did => { dumpDecl(out, pool, source, indent, did)?; },
        .Stmt sid => { dumpStmt(out, pool, source, indent, sid)?; },
        .Import iid => { dumpImport(out, pool, source, indent, iid)?; },
        .Export eid => { dumpExport(out, pool, source, indent, eid)?; },
    }
}

fn dumpImport(
    out: *OwnedBytes,
    pool: &AstPool,
    source: []const u8,
    indent: u32,
    iid: ImportStmtId,
): RaiiColError!void {
    const imp = pool.getImport(iid);
    writeIndent(out, indent)?;
    out.appendSlice("Import ")?;
    writeQuoted(out, pool.strSlice(source, imp.source))?;
    if (def_id := imp.default_specifier) {
        out.appendSlice(" default=")?;
        out.appendSlice(pool.identText(source, def_id))?;
    }
    const specs = pool.getIdSlice(imp.specifiers);
    if (specs.len > 0) {
        out.appendSlice(" {")?;
        let i: usize = 0;
        while (i < specs.len) : (i += 1) {
            if (i > 0) out.appendSlice(", ")?;
            const sp = pool.getImportSpec(specs[i]);
            const imp_name = pool.identText(source, sp.imported);
            const loc_name = pool.identText(source, sp.local);
            out.appendSlice(imp_name)?;
            if (!std.mem.eql(u8, imp_name, loc_name)) {
                out.appendSlice(" as ")?;
                out.appendSlice(loc_name)?;
            }
        }
        out.appendByte('}')?;
    }
    out.appendByte('\n')?;
}

fn dumpExport(
    out: *OwnedBytes,
    pool: &AstPool,
    source: []const u8,
    indent: u32,
    eid: ExportStmtId,
): RaiiColError!void {
    const exp = pool.getExport(eid);
    writeIndent(out, indent)?;
    out.appendSlice("Export")?;
    const specs = pool.getIdSlice(exp.specifiers);
    if (specs.len > 0) {
        out.appendSlice(" {")?;
        let i: usize = 0;
        while (i < specs.len) : (i += 1) {
            if (i > 0) out.appendSlice(", ")?;
            const sp = pool.getExportSpec(specs[i]);
            const loc_name = pool.identText(source, sp.local);
            const exp_name = pool.identText(source, sp.exported);
            out.appendSlice(loc_name)?;
            if (!std.mem.eql(u8, loc_name, exp_name)) {
                out.appendSlice(" as ")?;
                out.appendSlice(exp_name)?;
            }
        }
        out.appendByte('}')?;
    }
    if (src_ref := exp.source) {
        out.appendSlice(" from ")?;
        writeQuoted(out, pool.strSlice(source, src_ref))?;
    }
    out.appendByte('\n')?;
}

fn dumpMetaList(
    out: *OwnedBytes,
    pool: &AstPool,
    source: []const u8,
    indent: u32,
    range: IdRange,
): RaiiColError!void {
    const ids = pool.getIdSlice(range);
    let i: usize = 0;
    while (i < ids.len) : (i += 1) {
        const m = pool.getMetaItem(ids[i]);
        writeIndent(out, indent)?;
        out.appendSlice("Meta @")?;
        out.appendSlice(pool.identText(source, m.name))?;
        const args = pool.getIdSlice(m.args);
        if (args.len > 0) out.appendFmt(" ({} args)", .{args.len})?;
        out.appendByte('\n')?;
    }
}

fn dumpGenericParams(
    out: *OwnedBytes,
    pool: &AstPool,
    source: []const u8,
    range: IdRange,
): RaiiColError!void {
    const ids = pool.getIdSlice(range);
    if (ids.len == 0) return;
    out.appendByte('<')?;
    let i: usize = 0;
    while (i < ids.len) : (i += 1) {
        if (i > 0) out.appendSlice(", ")?;
        const gp = pool.getGenericParam(ids[i]);
        switch (gp) {
            .Type tp => {
                out.appendSlice(pool.identText(source, tp.ident))?;
                const bounds = pool.getIdSlice(tp.bounds);
                if (bounds.len > 0) {
                    out.appendSlice(": ")?;
                    let b: usize = 0;
                    while (b < bounds.len) : (b += 1) {
                        if (b > 0) out.appendSlice(" + ")?;
                        out.appendSlice(pool.identText(source, pool.getIdent(bounds[b])))?;
                    }
                }
            },
            .Const cp => {
                out.appendSlice("const ")?;
                out.appendSlice(pool.identText(source, cp.ident))?;
                out.appendSlice(": ")?;
                dumpTypeInline(out, pool, source, cp.ty)?;
            },
        }
    }
    out.appendByte('>')?;
}

fn dumpParamsInline(
    out: *OwnedBytes,
    pool: &AstPool,
    source: []const u8,
    range: IdRange,
): RaiiColError!void {
    out.appendByte('(')?;
    const ids = pool.getIdSlice(range);
    let i: usize = 0;
    while (i < ids.len) : (i += 1) {
        if (i > 0) out.appendSlice(", ")?;
        const p = pool.getParam(ids[i]);
        if (p.is_comptime) out.appendSlice("comptime ")?;
        if (p.is_noalias) out.appendSlice("noalias ")?;
        if (p.is_move) out.appendSlice("move ")?;
        if (p.is_mut) out.appendByte('*')?;
        out.appendSlice(pool.identText(source, p.ident))?;
        if (p.ty != NO_NODE) {
            out.appendSlice(": ")?;
            dumpTypeInline(out, pool, source, p.ty)?;
        }
    }
    out.appendByte(')')?;
}

fn dumpDecl(
    out: *OwnedBytes,
    pool: &AstPool,
    source: []const u8,
    indent: u32,
    did: DeclId,
): RaiiColError!void {
    if (did == NO_NODE) return;
    const d = pool.getDecl(did);
    switch (d) {
        .Func fid => { dumpFunction(out, pool, source, indent, fid)?; },
        .Class cid => { dumpClass(out, pool, source, indent, cid)?; },
        .Trait tid => { dumpTrait(out, pool, source, indent, tid)?; },
        .Impl iid => { dumpImpl(out, pool, source, indent, iid)?; },
        .Enum eid => { dumpEnum(out, pool, source, indent, eid)?; },
        .Interface iid => {
            const iface = pool.getInterface(iid);
            writeIndent(out, indent)?;
            out.appendSlice("Interface ")?;
            out.appendSlice(pool.identText(source, iface.ident))?;
            out.appendByte('\n')?;
            dumpMethodSigs(out, pool, source, indent + 1, iface.methods)?;
        },
        .ErrorSet esid => {
            const es = pool.getErrorSet(esid);
            writeIndent(out, indent)?;
            out.appendSlice("ErrorSet ")?;
            out.appendSlice(pool.identText(source, es.ident))?;
            out.appendSlice(" {")?;
            const vids = pool.getIdSlice(es.variants);
            let i: usize = 0;
            while (i < vids.len) : (i += 1) {
                if (i > 0) out.appendSlice(", ")?;
                out.appendSlice(pool.identText(source, pool.getIdent(vids[i])))?;
            }
            out.appendSlice("}\n")?;
        },
        .Meta mid => {
            writeIndent(out, indent)?;
            out.appendSlice("MetaDef ")?;
            out.appendSlice(pool.identText(source, pool.getMetaDef(mid).ident))?;
            out.appendByte('\n')?;
        },
        .Dec dcid => {
            writeIndent(out, indent)?;
            out.appendSlice("DecDef ")?;
            out.appendSlice(pool.identText(source, pool.getDecDef(dcid).ident))?;
            out.appendByte('\n')?;
        },
        .Macro mcid => {
            writeIndent(out, indent)?;
            out.appendSlice("MacroDef ")?;
            out.appendSlice(pool.identText(source, pool.getMacroDef(mcid).ident))?;
            out.appendByte('\n')?;
        },
        .TypeAlias taid => {
            const ta = pool.getTypeAlias(taid);
            writeIndent(out, indent)?;
            if (ta.is_pub) out.appendSlice("pub ")?;
            out.appendSlice("TypeAlias ")?;
            out.appendSlice(pool.identText(source, ta.ident))?;
            out.appendSlice(" = ")?;
            dumpTypeInline(out, pool, source, ta.target_ty)?;
            out.appendByte('\n')?;
        },
        .CfgIf cfid => {
            const cfg = pool.getCfgIf(cfid);
            writeLine(out, indent, "CfgIf")?;
            dumpExpr(out, pool, source, indent + 1, cfg.cond)?;
            const then_ids = pool.getIdSlice(cfg.then_items);
            let i: usize = 0;
            while (i < then_ids.len) : (i += 1) {
                dumpModuleItem(out, pool, source, indent + 1, then_ids[i])?;
            }
            const else_ids = pool.getIdSlice(cfg.else_items);
            if (else_ids.len > 0) {
                writeLine(out, indent, "CfgElse")?;
                let j: usize = 0;
                while (j < else_ids.len) : (j += 1) {
                    dumpModuleItem(out, pool, source, indent + 1, else_ids[j])?;
                }
            }
        },
        .CInclude ci => {
            writeIndent(out, indent)?;
            out.appendSlice("CInclude ")?;
            writeQuoted(out, pool.strSlice(source, ci.header))?;
            out.appendByte('\n')?;
        },
        .Fuzz fzid => { dumpFuzz(out, pool, source, indent, fzid)?; },
    }
}

fn dumpFunction(
    out: *OwnedBytes,
    pool: &AstPool,
    source: []const u8,
    indent: u32,
    fid: FuncId,
): RaiiColError!void {
    const f = pool.getFunc(fid);
    dumpMetaList(out, pool, source, indent, f.meta)?;
    writeIndent(out, indent)?;
    if (f.is_pub) out.appendSlice("pub ")?;
    if (f.is_static) out.appendSlice("static ")?;
    if (f.is_unsafe) out.appendSlice("unsafe ")?;
    if (f.is_async) out.appendSlice("async ")?;
    out.appendSlice("Func ")?;
    out.appendSlice(pool.identText(source, f.ident))?;
    dumpGenericParams(out, pool, source, f.generic_params)?;
    dumpParamsInline(out, pool, source, f.params)?;
    if (f.return_type != NO_NODE) {
        out.appendSlice(": ")?;
        dumpTypeInline(out, pool, source, f.return_type)?;
    }
    out.appendByte('\n')?;
    dumpBlock(out, pool, source, indent + 1, f.body)?;
}

fn dumpClass(
    out: *OwnedBytes,
    pool: &AstPool,
    source: []const u8,
    indent: u32,
    cid: ClassId,
): RaiiColError!void {
    const c = pool.getClass(cid);
    dumpMetaList(out, pool, source, indent, c.meta)?;
    writeIndent(out, indent)?;
    if (c.is_pub) out.appendSlice("pub ")?;
    if (c.is_static) out.appendSlice("static ")?;
    if (c.is_ref) out.appendSlice("ref ")?;
    out.appendSlice(if (c.is_union) "Union " else "Class ")?;
    out.appendSlice(pool.identText(source, c.ident))?;
    dumpGenericParams(out, pool, source, c.generic_params)?;
    if (ext := c.extends) {
        out.appendSlice(" extends ")?;
        out.appendSlice(pool.identText(source, ext))?;
    }
    const impls = pool.getIdSlice(c.implements);
    if (impls.len > 0) {
        out.appendSlice(" implements ")?;
        let i: usize = 0;
        while (i < impls.len) : (i += 1) {
            if (i > 0) out.appendSlice(", ")?;
            out.appendSlice(pool.identText(source, pool.getIdent(impls[i])))?;
        }
    }
    out.appendByte('\n')?;
    const fids = pool.getIdSlice(c.fields);
    let fi: usize = 0;
    while (fi < fids.len) : (fi += 1) {
        const fl = pool.getField(fids[fi]);
        writeIndent(out, indent + 1)?;
        if (fl.is_pub) out.appendSlice("pub ")?;
        if (fl.is_static) out.appendSlice("static ")?;
        out.appendSlice("Field ")?;
        out.appendSlice(pool.identText(source, fl.ident))?;
        out.appendSlice(": ")?;
        dumpTypeInline(out, pool, source, fl.ty)?;
        out.appendByte('\n')?;
        if (fl.default_expr != NO_NODE) dumpExpr(out, pool, source, indent + 2, fl.default_expr)?;
    }
    const mids = pool.getIdSlice(c.methods);
    let mi: usize = 0;
    while (mi < mids.len) : (mi += 1) {
        dumpFunction(out, pool, source, indent + 1, mids[mi])?;
    }
    const nids = pool.getIdSlice(c.nested_classes);
    let ni: usize = 0;
    while (ni < nids.len) : (ni += 1) {
        dumpClass(out, pool, source, indent + 1, nids[ni])?;
    }
}

fn dumpMethodSigs(
    out: *OwnedBytes,
    pool: &AstPool,
    source: []const u8,
    indent: u32,
    range: IdRange,
): RaiiColError!void {
    const ids = pool.getIdSlice(range);
    let i: usize = 0;
    while (i < ids.len) : (i += 1) {
        const m = pool.getMethodSig(ids[i]);
        writeIndent(out, indent)?;
        if (m.is_static) out.appendSlice("static ")?;
        if (m.is_unsafe) out.appendSlice("unsafe ")?;
        out.appendSlice("MethodSig ")?;
        out.appendSlice(pool.identText(source, m.ident))?;
        dumpGenericParams(out, pool, source, m.generic_params)?;
        dumpParamsInline(out, pool, source, m.params)?;
        if (m.return_type != NO_NODE) {
            out.appendSlice(": ")?;
            dumpTypeInline(out, pool, source, m.return_type)?;
        }
        out.appendByte('\n')?;
        if (blk := m.default_body) dumpBlock(out, pool, source, indent + 1, blk)?;
    }
}

fn dumpTrait(
    out: *OwnedBytes,
    pool: &AstPool,
    source: []const u8,
    indent: u32,
    tid: TraitDeclId,
): RaiiColError!void {
    const t = pool.getTrait(tid);
    writeIndent(out, indent)?;
    out.appendSlice("Trait ")?;
    out.appendSlice(pool.identText(source, t.ident))?;
    dumpGenericParams(out, pool, source, t.generic_params)?;
    out.appendByte('\n')?;
    dumpMethodSigs(out, pool, source, indent + 1, t.methods)?;
}

fn dumpImpl(
    out: *OwnedBytes,
    pool: &AstPool,
    source: []const u8,
    indent: u32,
    iid: ImplDeclId,
): RaiiColError!void {
    const imp = pool.getImpl(iid);
    writeIndent(out, indent)?;
    out.appendSlice("Impl ")?;
    out.appendSlice(pool.identText(source, imp.trait_name))?;
    out.appendSlice(" for ")?;
    out.appendSlice(pool.identText(source, imp.target_name))?;
    out.appendByte('\n')?;
    const mids = pool.getIdSlice(imp.methods);
    let i: usize = 0;
    while (i < mids.len) : (i += 1) {
        dumpFunction(out, pool, source, indent + 1, mids[i])?;
    }
}

fn dumpEnum(
    out: *OwnedBytes,
    pool: &AstPool,
    source: []const u8,
    indent: u32,
    eid: EnumDeclId,
): RaiiColError!void {
    const en = pool.getEnum(eid);
    writeIndent(out, indent)?;
    out.appendSlice("Enum ")?;
    out.appendSlice(pool.identText(source, en.ident))?;
    if (en.tag_type != NO_NODE) {
        out.appendSlice(": ")?;
        dumpTypeInline(out, pool, source, en.tag_type)?;
    }
    out.appendByte('\n')?;
    const vids = pool.getIdSlice(en.variants);
    let i: usize = 0;
    while (i < vids.len) : (i += 1) {
        const v = pool.getEnumVariant(vids[i]);
        writeIndent(out, indent + 1)?;
        out.appendSlice("Variant ")?;
        out.appendSlice(pool.identText(source, v.ident))?;
        if (v.tuple_type != NO_NODE) {
            out.appendSlice(": ")?;
            dumpTypeInline(out, pool, source, v.tuple_type)?;
        }
        if (fr := v.from_err) {
            out.appendSlice(" from ")?;
            out.appendSlice(pool.identText(source, fr))?;
        }
        out.appendByte('\n')?;
        if (v.value != NO_NODE) dumpExpr(out, pool, source, indent + 2, v.value)?;
    }
    const mids = pool.getIdSlice(en.methods);
    let m: usize = 0;
    while (m < mids.len) : (m += 1) {
        dumpFunction(out, pool, source, indent + 1, mids[m])?;
    }
}

fn dumpFuzz(
    out: *OwnedBytes,
    pool: &AstPool,
    source: []const u8,
    indent: u32,
    fzid: FuzzDeclId,
): RaiiColError!void {
    const fz = pool.getFuzz(fzid);
    writeIndent(out, indent)?;
    out.appendSlice("Fuzz ")?;
    out.appendSlice(pool.strSlice(source, fz.name))?;
    out.appendByte('(')?;
    out.appendSlice(pool.strSlice(source, fz.param_name))?;
    if (fz.param_type != NO_NODE) {
        out.appendSlice(": ")?;
        dumpTypeInline(out, pool, source, fz.param_type)?;
    }
    out.appendSlice(")\n")?;
    dumpBlock(out, pool, source, indent + 1, fz.body)?;
}

fn dumpBlock(
    out: *OwnedBytes,
    pool: &AstPool,
    source: []const u8,
    indent: u32,
    blk: BlockStmt,
): RaiiColError!void {
    const sids = pool.getIdSlice(blk.body);
    let i: usize = 0;
    while (i < sids.len) : (i += 1) {
        dumpStmt(out, pool, source, indent, sids[i])?;
    }
}

// ============================================================================
// Statements
// ============================================================================

fn dumpStmt(
    out: *OwnedBytes,
    pool: &AstPool,
    source: []const u8,
    indent: u32,
    sid: StmtId,
): RaiiColError!void {
    if (sid == NO_NODE) return;
    const st = pool.getStmt(sid);
    switch (st) {
        .Expr eid => { dumpUnaryExpr(out, pool, source, indent, "ExprStmt", eid)?; },
        .Var vid => {
            const vd = pool.getVarDecl(vid);
            writeIndent(out, indent)?;
            if (vd.is_pub) out.appendSlice("pub ")?;
            if (vd.is_threadlocal) out.appendSlice("@tls ")?;
            if (vd.is_comptime) out.appendSlice("comptime ")?;
            out.appendSlice(if (vd.kind == VarDeclKind.Const) "ConstDecl " else "LetDecl ")?;
            dumpPatternInline(out, pool, source, vd.pat)?;
            if (vd.ty != NO_NODE) {
                out.appendSlice(": ")?;
                dumpTypeInline(out, pool, source, vd.ty)?;
            }
            out.appendByte('\n')?;
            if (vd.init_expr != NO_NODE) dumpExpr(out, pool, source, indent + 1, vd.init_expr)?;
        },
        .Return ret => {
            writeLine(out, indent, "Return")?;
            if (ret.arg != NO_NODE) dumpExpr(out, pool, source, indent + 1, ret.arg)?;
        },
        .Break => { writeLine(out, indent, "Break")?; },
        .Continue => { writeLine(out, indent, "Continue")?; },
        .If iid => {
            const ifs = pool.getIfStmt(iid);
            writeIndent(out, indent)?;
            if (ifs.is_comptime) out.appendSlice("comptime ")?;
            out.appendSlice("If")?;
            if (cap := ifs.capture) {
                out.appendSlice(" capture=")?;
                if (ifs.is_ptr_capture) out.appendByte('*')?;
                out.appendSlice(pool.identText(source, cap))?;
            }
            out.appendByte('\n')?;
            dumpExpr(out, pool, source, indent + 1, ifs.cond)?;
            dumpStmt(out, pool, source, indent + 1, ifs.cons)?;
            if (ifs.alt != NO_NODE) {
                writeLine(out, indent, "Else")?;
                dumpStmt(out, pool, source, indent + 1, ifs.alt)?;
            }
        },
        .While wid => {
            const wh = pool.getWhileStmt(wid);
            writeIndent(out, indent)?;
            if (wh.is_inline) out.appendSlice("inline ")?;
            out.appendSlice("While")?;
            if (lbl := wh.label) {
                out.appendSlice(" :")?;
                out.appendSlice(pool.identText(source, lbl))?;
            }
            out.appendByte('\n')?;
            dumpExpr(out, pool, source, indent + 1, wh.cond)?;
            dumpStmt(out, pool, source, indent + 1, wh.body)?;
        },
        .For fid => {
            const fr = pool.getForStmt(fid);
            writeIndent(out, indent)?;
            if (fr.is_comptime) out.appendSlice("comptime ")?;
            out.appendSlice("For ")?;
            dumpPatternInline(out, pool, source, fr.pat)?;
            out.appendByte('\n')?;
            dumpExpr(out, pool, source, indent + 1, fr.expr)?;
            dumpStmt(out, pool, source, indent + 1, fr.body)?;
        },
        .Match mid => { dumpMatchExpr(out, pool, source, indent, mid)?; },
        .Spawn spid => { dumpSpawnExpr(out, pool, source, indent, spid)?; },
        .Defer dsid => {
            writeLine(out, indent, "Defer")?;
            dumpStmt(out, pool, source, indent + 1, dsid)?;
        },
        .ErrDefer dsid => {
            writeLine(out, indent, "ErrDefer")?;
            dumpStmt(out, pool, source, indent + 1, dsid)?;
        },
        .ComptimeBlock blk => { dumpNamedBlock(out, pool, source, indent, "ComptimeBlock", blk)?; },
        .Block blk => { dumpNamedBlock(out, pool, source, indent, "Block", blk)?; },
        .UnsafeBlock blk => { dumpNamedBlock(out, pool, source, indent, "UnsafeBlock", blk)?; },
        .ArenaBlock blk => { dumpNamedBlock(out, pool, source, indent, "ArenaBlock", blk)?; },
        .TryCatch tcid => {
            const tc = pool.getTryCatch(tcid);
            dumpNamedBlock(out, pool, source, indent, "TryCatch", tc.try_block)?;
            if (tc.catch_body != NO_NODE) {
                writeIndent(out, indent)?;
                out.appendSlice("Catch")?;
                if (eid := tc.err_ident) {
                    out.appendByte(' ')?;
                    out.appendSlice(pool.identText(source, eid))?;
                }
                out.appendByte('\n')?;
                dumpStmt(out, pool, source, indent + 1, tc.catch_body)?;
            }
        },
        .Func fid => { dumpFunction(out, pool, source, indent, fid)?; },
        .Fuzz fzid => { dumpFuzz(out, pool, source, indent, fzid)?; },
    }
}

// ============================================================================
// Expressions
// ============================================================================

fn dumpMatchExpr(
    out: *OwnedBytes,
    pool: &AstPool,
    source: []const u8,
    indent: u32,
    mid: MatchExprId,
): RaiiColError!void {
    const m = pool.getMatchExpr(mid);
    writeLine(out, indent, "Match")?;
    dumpExpr(out, pool, source, indent + 1, m.disc)?;
    const arm_ids = pool.getIdSlice(m.arms);
    let i: usize = 0;
    while (i < arm_ids.len) : (i += 1) {
        const arm = pool.getMatchArm(arm_ids[i]);
        writeIndent(out, indent + 1)?;
        out.appendSlice("Arm ")?;
        dumpPatternInline(out, pool, source, arm.pat)?;
        if (arm.guard != NO_NODE) out.appendSlice(" if ...")?;
        out.appendByte('\n')?;
        if (arm.guard != NO_NODE) dumpExpr(out, pool, source, indent + 2, arm.guard)?;
        dumpStmt(out, pool, source, indent + 2, arm.body)?;
    }
}

fn dumpSpawnExpr(
    out: *OwnedBytes,
    pool: &AstPool,
    source: []const u8,
    indent: u32,
    spid: SpawnExprId,
): RaiiColError!void {
    const sp = pool.getSpawnExpr(spid);
    writeLine(out, indent, "Spawn")?;
    dumpExpr(out, pool, source, indent + 1, sp.callee)?;
    dumpExprList(out, pool, source, indent + 1, sp.args)?;
}

fn dumpLitInline(
    out: *OwnedBytes,
    pool: &AstPool,
    source: []const u8,
    lit: Lit,
): RaiiColError!void {
    switch (lit) {
        .Int v => { out.appendFmt("Int({})", .{v})?; },
        .Float v => { out.appendFmt("Float({d})", .{v})?; },
        .Str sr => {
            out.appendSlice("Str(")?;
            writeQuoted(out, pool.strSlice(source, sr))?;
            out.appendByte(')')?;
        },
        .Bool b => { out.appendSlice(if (b) "Bool(true)" else "Bool(false)")?; },
        .Null => { out.appendSlice("Null")?; },
        .Undefined => { out.appendSlice("Undefined")?; },
    }
}

fn dumpExpr(
    out: *OwnedBytes,
    pool: &AstPool,
    source: []const u8,
    indent: u32,
    eid: ExprId,
): RaiiColError!void {
    if (eid == NO_NODE) return;
    const node = pool.getExpr(eid);
    switch (node) {
        .Ident id => {
            writeIndent(out, indent)?;
            out.appendSlice("Ident ")?;
            out.appendSlice(pool.identText(source, id))?;
            out.appendByte('\n')?;
        },
        .Lit lit => {
            writeIndent(out, indent)?;
            out.appendSlice("Lit ")?;
            dumpLitInline(out, pool, source, lit)?;
            out.appendByte('\n')?;
        },
        .Bin b => {
            writeIndent(out, indent)?;
            out.appendSlice("Bin ")?;
            out.appendSlice(binaryOpSymbol(b.op))?;
            out.appendByte('\n')?;
            dumpExpr(out, pool, source, indent + 1, b.left)?;
            dumpExpr(out, pool, source, indent + 1, b.right)?;
        },
        .Call c => {
            writeLine(out, indent, if (c.is_comptime) "comptime Call" else "Call")?;
            dumpExpr(out, pool, source, indent + 1, c.callee)?;
            dumpExprList(out, pool, source, indent + 1, c.args)?;
        },
        .New c => {
            writeLine(out, indent, "New")?;
            dumpExpr(out, pool, source, indent + 1, c.callee)?;
            dumpExprList(out, pool, source, indent + 1, c.args)?;
        },
        .OptCall c => {
            writeLine(out, indent, "OptCall")?;
            dumpExpr(out, pool, source, indent + 1, c.callee)?;
            dumpExprList(out, pool, source, indent + 1, c.args)?;
        },
        .Member mid => {
            const m = pool.getMemberExpr(mid);
            writeIndent(out, indent)?;
            out.appendSlice("Member .")?;
            out.appendSlice(pool.identText(source, m.prop))?;
            out.appendByte('\n')?;
            dumpExpr(out, pool, source, indent + 1, m.obj)?;
        },
        .OptMember mid => {
            const m = pool.getMemberExpr(mid);
            writeIndent(out, indent)?;
            out.appendSlice("OptMember ?.")?;
            out.appendSlice(pool.identText(source, m.prop))?;
            out.appendByte('\n')?;
            dumpExpr(out, pool, source, indent + 1, m.obj)?;
        },
        .Slice s => {
            writeLine(out, indent, "Slice")?;
            dumpExpr(out, pool, source, indent + 1, s.obj)?;
            if (s.start != NO_NODE) dumpExpr(out, pool, source, indent + 1, s.start)?;
            if (s.end != NO_NODE) dumpExpr(out, pool, source, indent + 1, s.end)?;
        },
        .Match mid => { dumpMatchExpr(out, pool, source, indent, mid)?; },
        .Spawn spid => { dumpSpawnExpr(out, pool, source, indent, spid)?; },
        .Receive ty => {
            writeIndent(out, indent)?;
            out.appendSlice("Receive")?;
            if (ty != NO_NODE) {
                out.appendByte(' ')?;
                dumpTypeInline(out, pool, source, ty)?;
            }
            out.appendByte('\n')?;
        },
        .Zig z => {
            writeIndent(out, indent)?;
            out.appendSlice("Zig ")?;
            writeQuoted(out, pool.strSlice(source, z.code))?;
            out.appendByte('\n')?;
        },
        .Question q => { dumpUnaryExpr(out, pool, source, indent, "Question", q)?; },
        .QuestionFallback qf => { dumpPairExpr(out, pool, source, indent, "QuestionFallback", qf.expr, qf.fallback)?; },
        .NullCoalesce nc => { dumpPairExpr(out, pool, source, indent, "NullCoalesce", nc.left, nc.right)?; },
        .Catch cid => {
            const c = pool.getCatchExpr(cid);
            writeLine(out, indent, "Catch")?;
            dumpExpr(out, pool, source, indent + 1, c.expr)?;
            dumpStmt(out, pool, source, indent + 1, c.body)?;
        },
        .ErrWrap e => { dumpUnaryExpr(out, pool, source, indent, "ErrWrap", e)?; },
        .BoxNew b => { dumpUnaryExpr(out, pool, source, indent, "BoxNew", b)?; },
        .Downcast did => {
            const dc = pool.getDowncastExpr(did);
            writeIndent(out, indent)?;
            out.appendSlice("Downcast ")?;
            out.appendSlice(pool.identText(source, dc.target_ty))?;
            out.appendByte('\n')?;
            dumpExpr(out, pool, source, indent + 1, dc.obj)?;
        },
        .Array items => {
            writeLine(out, indent, "Array")?;
            dumpExprList(out, pool, source, indent + 1, items)?;
        },
        .ArrayRepeat ar => { dumpPairExpr(out, pool, source, indent, "ArrayRepeat", ar.val, ar.count)?; },
        .Object fields => {
            writeLine(out, indent, "Object")?;
            dumpObjectFields(out, pool, source, indent + 1, fields)?;
        },
        .Dict fields => {
            writeLine(out, indent, "Dict")?;
            dumpObjectFields(out, pool, source, indent + 1, fields)?;
        },
        .Index idx => { dumpPairExpr(out, pool, source, indent, "Index", idx.obj, idx.index)?; },
        .Arrow aid => {
            const ar = pool.getArrowExpr(aid);
            writeLine(out, indent, if (ar.is_async) "async Arrow" else "Arrow")?;
            switch (ar.body) {
                .Expr ex => { dumpExpr(out, pool, source, indent + 1, ex)?; },
                .Block blk => { dumpBlock(out, pool, source, indent + 1, blk)?; },
            }
        },
        .EnumInit eiid => {
            const ei = pool.getEnumInit(eiid);
            writeIndent(out, indent)?;
            out.appendSlice("EnumInit ")?;
            out.appendSlice(pool.identText(source, ei.enum_name))?;
            if (!ei.variant_name.sym.isEmpty()) {
                out.appendByte('.')?;
                out.appendSlice(pool.identText(source, ei.variant_name))?;
            }
            out.appendByte('\n')?;
            if (frange := ei.fields) {
                const fids = pool.getIdSlice(frange);
                let i: usize = 0;
                while (i < fids.len) : (i += 1) {
                    const f = pool.getEnumInitField(fids[i]);
                    writeIndent(out, indent + 1)?;
                    out.appendSlice(pool.identText(source, f.key))?;
                    out.appendSlice(":\n")?;
                    dumpExpr(out, pool, source, indent + 2, f.val)?;
                }
            }
            if (trange := ei.tuple_args) dumpExprList(out, pool, source, indent + 1, trange)?;
        },
        .Template tid => {
            const tpl = pool.getTemplate(tid);
            writeIndent(out, indent)?;
            out.appendFmt("Template ({} quasis, {} exprs)\n", .{ tpl.quasis.len, tpl.expressions.len })?;
            dumpExprList(out, pool, source, indent + 1, tpl.expressions)?;
        },
        .Await a => { dumpUnaryExpr(out, pool, source, indent, "Await", a)?; },
        .Move m => { dumpUnaryExpr(out, pool, source, indent, "Move", m)?; },
        .Borrow b => { dumpUnaryExpr(out, pool, source, indent, if (b.is_mut) "MutBorrow" else "Borrow", b.expr)?; },
        .Builtin b => {
            writeIndent(out, indent)?;
            out.appendSlice("Builtin @")?;
            out.appendSlice(pool.strSlice(source, b.name))?;
            out.appendByte('\n')?;
            dumpExprList(out, pool, source, indent + 1, b.args)?;
        },
        .ReflectType rt => {
            writeIndent(out, indent)?;
            out.appendSlice("ReflectType ")?;
            dumpTypeInline(out, pool, source, rt.target_ty)?;
            out.appendByte('\n')?;
        },
        .TypeVal tv => {
            writeIndent(out, indent)?;
            out.appendSlice("TypeVal ")?;
            dumpTypeInline(out, pool, source, tv.target_ty)?;
            out.appendByte('\n')?;
        },
        .ReflectOf ro => { dumpUnaryExpr(out, pool, source, indent, "ReflectOf", ro.expr)?; },
        .PipePlaceholder => { writeLine(out, indent, "PipePlaceholder")?; },
        .Range r => { dumpPairExpr(out, pool, source, indent, if (r.inclusive) "Range ..=" else "Range ..", r.start, r.end)?; },
        .Cast c => {
            writeIndent(out, indent)?;
            out.appendSlice("Cast as ")?;
            dumpTypeInline(out, pool, source, c.target_ty)?;
            out.appendByte('\n')?;
            dumpExpr(out, pool, source, indent + 1, c.expr)?;
        },
        .Deref d => { dumpUnaryExpr(out, pool, source, indent, "Deref", d)?; },
        .Unwrap u => { dumpUnaryExpr(out, pool, source, indent, "Unwrap", u)?; },
        .BitNot b => { dumpUnaryExpr(out, pool, source, indent, "BitNot", b)?; },
        .Neg n => { dumpUnaryExpr(out, pool, source, indent, "Neg", n)?; },
        .Unsafe blk => { dumpNamedBlock(out, pool, source, indent, "UnsafeExpr", blk)?; },
        .Comptime blk => { dumpNamedBlock(out, pool, source, indent, "ComptimeExprBlock", blk)?; },
        .ComptimeExpr e => { dumpUnaryExpr(out, pool, source, indent, "ComptimeExpr", e)?; },
        .Arena blk => { dumpNamedBlock(out, pool, source, indent, "ArenaExpr", blk)?; },
        .If iid => {
            const ie = pool.getIfExpr(iid);
            writeLine(out, indent, "IfExpr")?;
            dumpExpr(out, pool, source, indent + 1, ie.cond)?;
            dumpExpr(out, pool, source, indent + 1, ie.cons)?;
            if (ie.alt != NO_NODE) dumpExpr(out, pool, source, indent + 1, ie.alt)?;
        },
        .Continue => { writeLine(out, indent, "ContinueExpr")?; },
        .LabeledContinue lcid => {
            writeIndent(out, indent)?;
            out.appendSlice("LabeledContinue :")?;
            out.appendSlice(pool.identText(source, pool.getLabeledContinue(lcid).label))?;
            out.appendByte('\n')?;
        },
        .Break br => {
            writeLine(out, indent, "BreakExpr")?;
            if (br.value != NO_NODE) dumpExpr(out, pool, source, indent + 1, br.value)?;
        },
        .LabeledBreak lbid => {
            const lb = pool.getLabeledBreak(lbid);
            writeIndent(out, indent)?;
            out.appendSlice("LabeledBreak :")?;
            out.appendSlice(pool.identText(source, lb.label))?;
            out.appendByte('\n')?;
            if (lb.value != NO_NODE) dumpExpr(out, pool, source, indent + 1, lb.value)?;
        },
        .LabeledBlock lkid => {
            const lk = pool.getLabeledBlock(lkid);
            writeIndent(out, indent)?;
            out.appendSlice("LabeledBlock")?;
            if (lbl := lk.label) {
                out.appendSlice(" :")?;
                out.appendSlice(pool.identText(source, lbl))?;
            }
            out.appendByte('\n')?;
            dumpBlock(out, pool, source, indent + 1, lk.block)?;
        },
        .While wh => {
            writeLine(out, indent, "WhileExpr")?;
            const ws = pool.getWhileStmt(wh.stmt);
            dumpExpr(out, pool, source, indent + 1, ws.cond)?;
            dumpStmt(out, pool, source, indent + 1, ws.body)?;
            if (wh.else_expr != NO_NODE) dumpExpr(out, pool, source, indent + 1, wh.else_expr)?;
        },
        .Return ret => {
            writeLine(out, indent, "ReturnExpr")?;
            if (ret.value != NO_NODE) dumpExpr(out, pool, source, indent + 1, ret.value)?;
        },
        .InlineAsm ia => {
            writeIndent(out, indent)?;
            out.appendSlice(if (ia.is_volatile) "InlineAsm(volatile) " else "InlineAsm ")?;
            writeQuoted(out, pool.strSlice(source, ia.content))?;
            out.appendByte('\n')?;
        },
        .ComptimeMap cm => {
            writeIndent(out, indent)?;
            out.appendSlice("ComptimeMap")?;
            if (cm.target_ty != NO_NODE) {
                out.appendByte(' ')?;
                dumpTypeInline(out, pool, source, cm.target_ty)?;
            }
            out.appendByte('\n')?;
            dumpObjectFields(out, pool, source, indent + 1, cm.entries)?;
        },
    }
}

fn dumpObjectFields(
    out: *OwnedBytes,
    pool: &AstPool,
    source: []const u8,
    indent: u32,
    range: IdRange,
): RaiiColError!void {
    const fids = pool.getIdSlice(range);
    let i: usize = 0;
    while (i < fids.len) : (i += 1) {
        const f = pool.getObjectField(fids[i]);
        writeIndent(out, indent)?;
        if (f.is_spread) {
            out.appendSlice("...\n")?;
        } else if (k := f.key) {
            out.appendSlice(pool.identText(source, k))?;
            out.appendSlice(":\n")?;
        } else {
            out.appendSlice("<anon>:\n")?;
        }
        dumpExpr(out, pool, source, indent + 1, f.val)?;
    }
}

// ============================================================================
// Inline Pattern & Type Formatters
// ============================================================================

fn dumpPatternInline(
    out: *OwnedBytes,
    pool: &AstPool,
    source: []const u8,
    pid: PatternId,
): RaiiColError!void {
    if (pid == NO_NODE) {
        out.appendSlice("<none>")?;
        return;
    }
    const pat = pool.getPattern(pid);
    switch (pat) {
        .Ident id => { out.appendSlice(pool.identText(source, id))?; },
        .Array range => {
            out.appendByte('[')?;
            const ids = pool.getIdSlice(range);
            let i: usize = 0;
            while (i < ids.len) : (i += 1) {
                if (i > 0) out.appendSlice(", ")?;
                dumpPatternInline(out, pool, source, ids[i])?;
            }
            out.appendByte(']')?;
        },
        .Tuple range => {
            out.appendByte('(')?;
            const ids = pool.getIdSlice(range);
            let i: usize = 0;
            while (i < ids.len) : (i += 1) {
                if (i > 0) out.appendSlice(", ")?;
                dumpPatternInline(out, pool, source, ids[i])?;
            }
            out.appendByte(')')?;
        },
        .Object range => {
            out.appendSlice("{ ")?;
            const ids = pool.getIdSlice(range);
            let i: usize = 0;
            while (i < ids.len) : (i += 1) {
                if (i > 0) out.appendSlice(", ")?;
                const prop = pool.getObjectPatProp(ids[i]);
                if (prop.is_rest) out.appendSlice("...")?;
                if (prop.mode == DestructureMode.MutBorrow) {
                    out.appendByte('*')?;
                } else if (prop.mode == DestructureMode.Move) {
                    out.appendSlice("move ")?;
                }
                out.appendSlice(pool.identText(source, prop.key))?;
                if (prop.val != NO_NODE) {
                    out.appendSlice(": ")?;
                    dumpPatternInline(out, pool, source, prop.val)?;
                }
            }
            out.appendSlice(" }")?;
        },
        .Enum eid => {
            const ep = pool.getEnumPattern(eid);
            out.appendSlice(pool.identText(source, ep.enum_name))?;
            out.appendByte('.')?;
            out.appendSlice(pool.identText(source, ep.variant_name))?;
            if (tp := ep.tuple_pats) {
                out.appendByte('(')?;
                const ids = pool.getIdSlice(tp);
                let i: usize = 0;
                while (i < ids.len) : (i += 1) {
                    if (i > 0) out.appendSlice(", ")?;
                    dumpPatternInline(out, pool, source, ids[i])?;
                }
                out.appendByte(')')?;
            }
            if (fp := ep.fields) {
                out.appendSlice(" { ")?;
                const ids = pool.getIdSlice(fp);
                let i: usize = 0;
                while (i < ids.len) : (i += 1) {
                    if (i > 0) out.appendSlice(", ")?;
                    out.appendSlice(pool.identText(source, pool.getObjectPatProp(ids[i]).key))?;
                }
                out.appendSlice(" }")?;
            }
        },
        .Lit lit => { dumpLitInline(out, pool, source, lit)?; },
        .Rest sub => {
            out.appendSlice("...")?;
            dumpPatternInline(out, pool, source, sub)?;
        },
        .Wildcard => { out.appendByte('*')?; },
        .Null => { out.appendSlice("null")?; },
        .Err sub => {
            out.appendSlice("err(")?;
            dumpPatternInline(out, pool, source, sub)?;
            out.appendByte(')')?;
        },
        .Range rid => {
            const rp = pool.getRangePattern(rid);
            dumpRangeBound(out, pool, source, rp.start)?;
            out.appendSlice(if (rp.inclusive) "..=" else "..")?;
            dumpRangeBound(out, pool, source, rp.end)?;
        },
        .Or range => {
            const ids = pool.getIdSlice(range);
            let i: usize = 0;
            while (i < ids.len) : (i += 1) {
                if (i > 0) out.appendSlice(" | ")?;
                dumpPatternInline(out, pool, source, ids[i])?;
            }
        },
        .Binding bp => {
            out.appendSlice(pool.identText(source, bp.ident))?;
            out.appendSlice(" := ")?;
            dumpPatternInline(out, pool, source, bp.subpat)?;
        },
        .TypeMatch tm => {
            out.appendSlice(pool.identText(source, tm.ident))?;
            out.appendSlice(": ")?;
            dumpTypeInline(out, pool, source, tm.ty)?;
        },
        .Type tid => { dumpTypeInline(out, pool, source, tid)?; },
        .Expr => { out.appendSlice("<expr>")?; },
    }
}

fn dumpRangeBound(
    out: *OwnedBytes,
    pool: &AstPool,
    source: []const u8,
    rb: RangeBound,
): RaiiColError!void {
    switch (rb) {
        .Int v => { out.appendFmt("{}", .{v})?; },
        .Ident id => { out.appendSlice(pool.identText(source, id))?; },
        .NegIdent id => {
            out.appendByte('-')?;
            out.appendSlice(pool.identText(source, id))?;
        },
    }
}

fn dumpErrorTypeInline(
    out: *OwnedBytes,
    pool: &AstPool,
    source: []const u8,
    et: ErrorType,
): RaiiColError!void {
    switch (et) {
        .Named id => { out.appendSlice(pool.identText(source, id))?; },
        .Union ids => {
            const list = pool.getIdSlice(ids);
            let i: usize = 0;
            while (i < list.len) : (i += 1) {
                if (i > 0) out.appendSlice(" || ")?;
                out.appendSlice(pool.identText(source, pool.getIdent(list[i])))?;
            }
        },
        .AnonSet ids => {
            out.appendSlice("err{")?;
            const list = pool.getIdSlice(ids);
            let i: usize = 0;
            while (i < list.len) : (i += 1) {
                if (i > 0) out.appendSlice(", ")?;
                out.appendSlice(pool.identText(source, pool.getIdent(list[i])))?;
            }
            out.appendByte('}')?;
        },
        .BoxDyn id => {
            out.appendSlice("Box<dyn ")?;
            out.appendSlice(pool.identText(source, id))?;
            out.appendByte('>')?;
        },
        .DefaultError => { out.appendSlice("Err")?; },
        .AnyErr => { out.appendSlice("AnyErr")?; },
    }
}

fn dumpTypeInline(
    out: *OwnedBytes,
    pool: &AstPool,
    source: []const u8,
    tid: TypeId,
): RaiiColError!void {
    if (tid == NO_NODE) {
        out.appendSlice("<none>")?;
        return;
    }
    const ty = pool.getType(tid);
    switch (ty) {
        .U8 => { out.appendSlice("u8")?; },
        .I8 => { out.appendSlice("i8")?; },
        .U16 => { out.appendSlice("u16")?; },
        .I16 => { out.appendSlice("i16")?; },
        .I32 => { out.appendSlice("i32")?; },
        .U32 => { out.appendSlice("u32")?; },
        .I64 => { out.appendSlice("i64")?; },
        .U64 => { out.appendSlice("u64")?; },
        .I128 => { out.appendSlice("i128")?; },
        .U128 => { out.appendSlice("u128")?; },
        .ISize => { out.appendSlice("isize")?; },
        .USize => { out.appendSlice("usize")?; },
        .F32 => { out.appendSlice("f32")?; },
        .F64 => { out.appendSlice("f64")?; },
        .Bool => { out.appendSlice("bool")?; },
        .String => { out.appendSlice("string")?; },
        .Void => { out.appendSlice("void")?; },
        .Any => { out.appendSlice("any")?; },
        .PID => { out.appendSlice("PID")?; },
        .Unknown => { out.appendSlice("unknown")?; },
        .CStr => { out.appendSlice("cstr")?; },
        .Auto => { out.appendSlice("auto")?; },
        .Array elem => {
            out.appendSlice("[]")?;
            dumpTypeInline(out, pool, source, elem)?;
        },
        .FixedArray fa => {
            out.appendByte('[')?;
            dumpTypeInline(out, pool, source, fa.elem)?;
            out.appendSlice("; ")?;
            switch (fa.size) {
                .Literal n => { out.appendFmt("{}", .{n})?; },
                .Ident id => { out.appendSlice(pool.identText(source, id))?; },
                .Expr sr => { out.appendSlice(pool.strSlice(source, sr))?; },
            }
            out.appendByte(']')?;
        },
        .Map mp => {
            out.appendSlice("Map<")?;
            dumpTypeInline(out, pool, source, mp.key)?;
            out.appendSlice(", ")?;
            dumpTypeInline(out, pool, source, mp.val)?;
            out.appendByte('>')?;
        },
        .Dict dp => {
            out.appendSlice("Dict<")?;
            dumpTypeInline(out, pool, source, dp.key)?;
            out.appendSlice(", ")?;
            dumpTypeInline(out, pool, source, dp.val)?;
            out.appendByte('>')?;
        },
        .Set elem => {
            out.appendSlice("Set<")?;
            dumpTypeInline(out, pool, source, elem)?;
            out.appendByte('>')?;
        },
        .Tuple elems => {
            out.appendByte('[')?;
            const ids = pool.getIdSlice(elems);
            let i: usize = 0;
            while (i < ids.len) : (i += 1) {
                if (i > 0) out.appendSlice(", ")?;
                dumpTypeInline(out, pool, source, ids[i])?;
            }
            out.appendByte(']')?;
        },
        .Object fields => {
            out.appendSlice("{ ")?;
            const ids = pool.getIdSlice(fields);
            let i: usize = 0;
            while (i < ids.len) : (i += 1) {
                if (i > 0) out.appendSlice(", ")?;
                const fl = pool.getField(ids[i]);
                out.appendSlice(pool.identText(source, fl.ident))?;
                out.appendSlice(": ")?;
                dumpTypeInline(out, pool, source, fl.ty)?;
            }
            out.appendSlice(" }")?;
        },
        .Ref id => { out.appendSlice(pool.identText(source, id))?; },
        .Fn ft => {
            out.appendByte('(')?;
            const pids = pool.getIdSlice(ft.params);
            let i: usize = 0;
            while (i < pids.len) : (i += 1) {
                if (i > 0) out.appendSlice(", ")?;
                dumpTypeInline(out, pool, source, pids[i])?;
            }
            out.appendSlice("): ")?;
            dumpTypeInline(out, pool, source, ft.ret)?;
        },
        .CFn ft => {
            out.appendSlice("@c (")?;
            const pids = pool.getIdSlice(ft.params);
            let i: usize = 0;
            while (i < pids.len) : (i += 1) {
                if (i > 0) out.appendSlice(", ")?;
                dumpTypeInline(out, pool, source, pids[i])?;
            }
            out.appendSlice("): ")?;
            dumpTypeInline(out, pool, source, ft.ret)?;
        },
        .ErrorUnion inner => {
            dumpTypeInline(out, pool, source, inner)?;
            out.appendByte('!')?;
        },
        .ResultType rt => {
            dumpTypeInline(out, pool, source, rt.ok_ty)?;
            out.appendSlice(" ! ")?;
            dumpErrorTypeInline(out, pool, source, rt.err_ty)?;
        },
        .Optional inner => {
            dumpTypeInline(out, pool, source, inner)?;
            out.appendByte('?')?;
        },
        .BorrowType bt => {
            out.appendByte(if (bt.is_mut) '*' else '&')?;
            dumpTypeInline(out, pool, source, bt.inner)?;
        },
        .Shared inner => {
            out.appendSlice("Shared<")?;
            dumpTypeInline(out, pool, source, inner)?;
            out.appendByte('>')?;
        },
        .BoxDyn id => {
            out.appendSlice("Box<dyn ")?;
            out.appendSlice(pool.identText(source, id))?;
            out.appendByte('>')?;
        },
        .BareDyn id => {
            out.appendSlice("dyn ")?;
            out.appendSlice(pool.identText(source, id))?;
        },
        .RawPtr rp => {
            let d: usize = 0;
            while (d < rp.depth) : (d += 1) out.appendByte('*')?;
            dumpTypeInline(out, pool, source, rp.inner)?;
            out.appendByte('!')?;
        },
        .ManyRawPtr inner => {
            out.appendSlice("[*]")?;
            dumpTypeInline(out, pool, source, inner)?;
            out.appendByte('!')?;
        },
        .CPtr inner => {
            out.appendSlice("[*c]")?;
            dumpTypeInline(out, pool, source, inner)?;
        },
        .SentinelPtr sp => {
            out.appendSlice("[*:")?;
            out.appendSlice(pool.strSlice(source, sp.sentinel))?;
            out.appendByte(']')?;
            dumpTypeInline(out, pool, source, sp.inner)?;
        },
        .SentinelSlice ss => {
            out.appendSlice("[:")?;
            out.appendSlice(pool.strSlice(source, ss.sentinel))?;
            out.appendByte(']')?;
            dumpTypeInline(out, pool, source, ss.inner)?;
        },
        .Aligned al => {
            out.appendSlice(pool.strSlice(source, al.qual))?;
            out.appendByte(' ')?;
            dumpTypeInline(out, pool, source, al.inner)?;
        },
        .Conditional ct => {
            out.appendSlice("@if (...) ")?;
            dumpTypeInline(out, pool, source, ct.then_ty)?;
            out.appendSlice(" else ")?;
            dumpTypeInline(out, pool, source, ct.else_ty)?;
        },
    }
}
