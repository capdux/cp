// cpc_cp/src/sema/decl.cp
// 1:1 lossless port of `cpc/src/sema/decl.rs` + Pass 1 top-level registration:
// Top-level registration (meta, dec, macro, class/struct, trait, impl, enum,
// error set, func, type alias, cinclude, import, export, var/const),
// Pass 2 declaration body analysis (functions, classes/structs, traits, impls,
// enums, type aliases, fuzz blocks, generic bounds, trait method verification,
// receiver checks E0123/E0130, Strict-RAII checks), and match/for pattern binding.

import std from "std";
import { ManagedVec, ManagedStringMap, RaiiColError } from "cap:col";
import { Span, NO_NODE } from "../span.cp";
import {
    IdRange, Module, DeclId, FuncId, ClassId, TraitDeclId, ImplDeclId,
    EnumDeclId, PatternId, Field, VarDeclKind,
} from "../ast.cp";
import {
    SemaTypeId, NO_SEMA_TYPE, SemaStr,
    TY_U8, TY_ANY, TY_VOID,
} from "./types.cp";
import {
    Analyzer, SymbolKind, VarState, OwnershipState, FuncSig, isReservedWord, spanKey,
} from "./state.cp";
import {
    emitUndefinedSymbol, emitReservedIdent, emitDuplicateVarDecl, emitMultipleRestInPattern,
} from "./diag.cp";
import { hoistInnerFuncs } from "./coerce_ext.cp";
import {
    registerMetaDef, registerDecDef, registerMacroDef, validateMetaItems,
} from "./macros.cp";
import { checkBlockNllBorrows } from "./safety.cp";
import {
    cloneStringSet, restoreStringSet, checkStrictRaiiType,
    emitRedundantReadOnlyReceiver, emitTraitMissingMethod,
} from "./safety_raii.cp";
import { analyzeBlock, analyzeStmt } from "./stmt_expr.cp";

// ============================================================================
// Pass 1: Top-Level Registration & Post-Macro Refresh
// ============================================================================

pub fn registerZigSymbols(az: *Analyzer, code: []const u8): RaiiColError!void {
    let pos: usize = 0;
    while (pos < code.len) {
        let end = pos;
        while (end < code.len && code[end] != '\n') : (end += 1) {}
        const raw = code[pos..end];
        pos = if (end < code.len) (end + 1) else code.len;
        const trimmed = std.mem.trim(u8, raw, " \t\r");
        const stripped = if (std.mem.startsWith(u8, trimmed, "pub "))
            std.mem.trimStart(u8, trimmed[4..], " \t")
        else
            trimmed;
        let rest: []const u8 = &.{};
        let is_var = false;
        if (std.mem.startsWith(u8, stripped, "const ")) {
            rest = stripped[6..];
        } else if (std.mem.startsWith(u8, stripped, "var ")) {
            rest = stripped[4..];
            is_var = true;
        } else if (std.mem.startsWith(u8, stripped, "fn ")) {
            rest = stripped[3..];
        } else if (std.mem.startsWith(u8, stripped, "extern fn ")) {
            rest = stripped[10..];
        } else if (std.mem.startsWith(u8, stripped, "extern \"c\" fn ")) {
            rest = stripped[14..];
        } else {
            continue;
        }
        let id_end: usize = 0;
        while (id_end < rest.len) : (id_end += 1) {
            const ch = rest[id_end];
            const ok = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_';
            if (!ok) break;
        }
        if (id_end > 0) {
            az.defineGlobal(rest[0..id_end], SymbolKind{
                Var: VarState{ ty: TY_ANY, kind: if (is_var) VarDeclKind.Let else VarDeclKind.Const, is_mut: is_var },
            }, Span.empty())?;
        }
    }
}

pub fn extractZigSymbolsFromStmt(az: *Analyzer, stmt_id: u32): RaiiColError!void {
    if (stmt_id == NO_NODE) return;
    switch (az.pool.getStmt(stmt_id)) {
        .Expr => |eid| {
            if (eid != NO_NODE) {
                switch (az.pool.getExpr(eid)) {
                    .Zig => |z| registerZigSymbols(az, az.pool.strSlice(az.source, z.code))?,
                    else => {},
                }
            }
        },
        .Block => |b| {
            const sids = az.pool.getIdSlice(b.body);
            let i: usize = 0;
            while (i < sids.len) : (i += 1) { extractZigSymbolsFromStmt(az, sids[i])?; }
        },
        .UnsafeBlock => |b| {
            const sids = az.pool.getIdSlice(b.body);
            let i: usize = 0;
            while (i < sids.len) : (i += 1) { extractZigSymbolsFromStmt(az, sids[i])?; }
        },
        else => {},
    }
}

pub fn registerTopLevelItems(az: *Analyzer, mod: &Module): RaiiColError!bool {
    let ok = true;
    const count = mod.body.len as usize;
    let i: usize = 0;
    while (i < count) : (i += 1) {
        const item_id = az.pool.extra_ids.items[(mod.body.start as usize) + i];
        switch (az.pool.getItem(item_id)) {
            .Decl => |did| {
                switch (az.pool.getDecl(did)) {
                    .Meta => |mid| {
                        if (!registerMetaDef(az, az.pool.getMetaDef(mid))?) ok = false;
                    },
                    .Dec => |dec_id| registerDecDef(az, dec_id)?,
                    .Macro => |mac_id| registerMacroDef(az, mac_id)?,
                    .Class => |cid| { * = az.registerClassFromAst(cid)?; },
                    .Trait => |tid| { * = az.registerTraitFromAst(tid)?; },
                    .Impl => |iid| az.registerImplFromAst(iid)?,
                    .Enum => |eid| { * = az.registerEnumFromAst(eid)?; },
                    .ErrorSet => |esid| {
                        const es = az.pool.getErrorSet(esid);
                        const nm = az.pool.identText(az.source, es.ident);
                        az.defineGlobal(nm, SymbolKind{
                            Var: VarState{ ty: az.ty_pool.mkErrorSet(nm)?, kind: VarDeclKind.Const, decl_span: es.ident.span },
                        }, es.ident.span)?;
                    },
                    .Func => |fid| { * = az.registerFuncFromAst(fid)?; },
                    .TypeAlias => |ta_id| {
                        const ta = az.pool.getTypeAlias(ta_id);
                        const tname = az.pool.identText(az.source, ta.ident);
                        az.type_aliases.put(tname, az.astTypeToSemaType(ta.target_ty)?)?;
                        az.defineGlobal(tname, SymbolKind{
                            Var: VarState{ ty: TY_ANY, kind: VarDeclKind.Const, decl_span: ta.ident.span },
                        }, ta.ident.span)?;
                    },
                    .CInclude => |ci| {
                        az.defineGlobal("c", SymbolKind{
                            Var: VarState{ ty: TY_ANY, kind: VarDeclKind.Const, decl_span: ci.span },
                        }, ci.span)?;
                    },
                    else => {},
                }
            },
            .Import => |imp_id| {
                const imp = az.pool.getImport(imp_id);
                if (def_spec := imp.default_specifier) {
                    const dnm = az.pool.identText(az.source, def_spec);
                    if (!az.global_symbols.contains(dnm)) {
                        az.defineGlobal(dnm, SymbolKind{
                            Var: VarState{ ty: TY_ANY, kind: VarDeclKind.Const, decl_span: def_spec.span },
                        }, def_spec.span)?;
                    }
                }
                const specs = az.pool.getIdSlice(imp.specifiers);
                let si: usize = 0;
                while (si < specs.len) : (si += 1) {
                    const spec = az.pool.getImportSpec(specs[si]);
                    const lnm = az.pool.identText(az.source, spec.local);
                    if (!az.global_symbols.contains(lnm)) {
                        az.defineGlobal(lnm, SymbolKind{
                            Var: VarState{ ty: TY_ANY, kind: VarDeclKind.Const, decl_span: spec.local.span },
                        }, spec.local.span)?;
                    }
                }
            },
            .Export => |exp_id| {
                const exp = az.pool.getExport(exp_id);
                const specs = az.pool.getIdSlice(exp.specifiers);
                let si: usize = 0;
                while (si < specs.len) : (si += 1) {
                    const spec = az.pool.getExportSpec(specs[si]);
                    const enm = az.pool.identText(az.source, spec.exported);
                    if (!az.global_symbols.contains(enm)) {
                        az.defineGlobal(enm, SymbolKind{
                            Var: VarState{ ty: TY_ANY, kind: VarDeclKind.Const, decl_span: spec.exported.span },
                        }, spec.exported.span)?;
                    }
                }
            },
            .Stmt => |sid| {
                switch (az.pool.getStmt(sid)) {
                    .Var => |vid| {
                        const v = az.pool.getVarDecl(vid);
                        if (v.pat != NO_NODE) {
                            switch (az.pool.getPattern(v.pat)) {
                                .Ident => |id| {
                                    const nm = az.pool.identText(az.source, id);
                                    const vty = if (v.ty != NO_NODE) az.astTypeToSemaType(v.ty)? else TY_ANY;
                                    az.defineGlobal(nm, SymbolKind{
                                        Var: VarState{ ty: vty, kind: v.kind, is_mut: v.kind == VarDeclKind.Let, decl_span: id.span },
                                    }, id.span)?;
                                    if (v.kind == VarDeclKind.Const && v.init_expr != NO_NODE) {
                                        if (cval := az.evalIntExpr(v.init_expr)) {
                                            az.setConstInt(nm, cval)?;
                                        }
                                    }
                                },
                                else => {},
                            }
                        }
                    },
                    else => {},
                }
            },
        }
    }
    return ok;
}

pub fn refreshExpandedDeclarations(az: *Analyzer, mod: &Module): RaiiColError!void {
    const count = mod.body.len as usize;
    let i: usize = 0;
    while (i < count) : (i += 1) {
        const item_id = az.pool.extra_ids.items[(mod.body.start as usize) + i];
        switch (az.pool.getItem(item_id)) {
            .Decl => |did| {
                switch (az.pool.getDecl(did)) {
                    .Class => |cid| { * = az.registerClassFromAst(cid)?; },
                    .Enum => |eid| { * = az.registerEnumFromAst(eid)?; },
                    .TypeAlias => |ta_id| {
                        const ta = az.pool.getTypeAlias(ta_id);
                        az.type_aliases.put(az.pool.identText(az.source, ta.ident), az.astTypeToSemaType(ta.target_ty)?)?;
                    },
                    else => {},
                }
            },
            .Stmt => |sid| {
                switch (az.pool.getStmt(sid)) {
                    .Var => |vid| {
                        const v = az.pool.getVarDecl(vid);
                        if (v.kind == VarDeclKind.Const && v.ty == NO_NODE && v.pat != NO_NODE && v.init_expr != NO_NODE) {
                            switch (az.pool.getPattern(v.pat)) {
                                .Ident => |id| {
                                    if (alias_ty := az.extractConstTypeAlias(v.init_expr)?) {
                                        az.type_aliases.put(az.pool.identText(az.source, id), alias_ty)?;
                                    }
                                },
                                else => {},
                            }
                        }
                    },
                    else => {},
                }
            },
            else => {},
        }
    }
}

// ============================================================================
// Pass 2: Declaration Body Analysis (`analyzeDecl`)
// ============================================================================

fn pushGenericBounds(az: *Analyzer, gp_range: IdRange, added: *ManagedVec<SemaStr>): RaiiColError!void {
    const gids = az.pool.getIdSlice(gp_range);
    let i: usize = 0;
    while (i < gids.len) : (i += 1) {
        switch (az.pool.getGenericParam(gids[i])) {
            .Type => |gt| {
                const gname = az.pool.identText(az.source, gt.ident);
                const bids = az.pool.getIdSlice(gt.bounds);
                let bstrs = ManagedVec<SemaStr>.init(az.alloc);
                let bi: usize = 0;
                while (bi < bids.len) : (bi += 1) {
                    bstrs.push(az.ty_pool.internStr(az.pool.identText(az.source, az.pool.getIdent(bids[bi])))?)?;
                }
                az.active_generic_bounds.put(gname, az.ty_pool.pushStrList(bstrs.asSlice())?)?;
                added.push(az.ty_pool.internStr(gname)?)?;
            },
            else => {},
        }
    }
}

fn popGenericBounds(az: *Analyzer, added: &ManagedVec<SemaStr>) {
    let i: usize = 0;
    while (i < added.len) : (i += 1) {
        * = az.active_generic_bounds.remove(az.ty_pool.strSlice(added.items[i]));
    }
}

fn defineGenericParamsInScope(az: *Analyzer, gp_range: IdRange): RaiiColError!void {
    const gids = az.pool.getIdSlice(gp_range);
    let i: usize = 0;
    while (i < gids.len) : (i += 1) {
        switch (az.pool.getGenericParam(gids[i])) {
            .Type => |gt| {
                const nm = az.pool.identText(az.source, gt.ident);
                az.define(nm, SymbolKind{
                    Var: VarState{ ty: az.ty_pool.mkRef(nm)?, kind: VarDeclKind.Const, decl_span: gt.ident.span },
                }, gt.ident.span)?;
            },
            .Const => |gc| {
                const nm = az.pool.identText(az.source, gc.ident);
                az.define(nm, SymbolKind{
                    Var: VarState{ ty: az.astTypeToSemaType(gc.ty)?, kind: VarDeclKind.Const, decl_span: gc.ident.span },
                }, gc.ident.span)?;
            },
        }
    }
}

fn isKnownAsyncBuiltinType(sym: []const u8): bool {
    const known: [27]([]const u8) = [
        "JsVal", "Error", "Task", "Map", "Set", "Dict", "RegExp", "Buffer", "Array",
        "Promise", "Message", "Allocator", "String", "Object", "Function", "Date", "URL",
        "Response", "Request", "Headers", "Uint8Array", "Int32Array", "Float64Array",
        "ArrayBuffer", "WebSocket", "Event", "Blob",
    ];
    let i: usize = 0;
    while (i < known.len) : (i += 1) {
        if (std.mem.eql(u8, sym, known[i])) return true;
    }
    return std.mem.eql(u8, sym, "File");
}

pub fn analyzeDecl(az: *Analyzer, decl_id: DeclId): RaiiColError!bool {
    if (decl_id == NO_NODE) return true;
    switch (az.pool.getDecl(decl_id)) {
        .Meta => |mid| return validateMetaItems(az, az.pool.getMetaDef(mid).meta, "meta"),
        .Dec => |did| {
            const d = az.pool.getDecDef(did);
            if (!validateMetaItems(az, d.meta, "dec")?) return false;
            az.enterScope()?;
            const pids = az.pool.getIdSlice(d.params);
            let i: usize = 0;
            while (i < pids.len) : (i += 1) {
                const p = az.pool.getParam(pids[i]);
                const pkind = SymbolKind{
                    Var: VarState{ ty: az.astTypeToSemaType(p.ty)?, kind: VarDeclKind.Let, is_mut: true, decl_span: p.ident.span },
                };
                az.define(az.pool.identText(az.source, p.ident), pkind, p.ident.span)?;
                az.symbol_map.put(spanKey(p.ident.span), pkind)?;
            }
            const ok = analyzeBlock(az, d.body)?;
            az.exitScope();
            return ok;
        },
        .Macro => |mid| {
            const m = az.pool.getMacroDef(mid);
            if (!validateMetaItems(az, m.meta, "macro")?) return false;
            az.enterScope()?;
            const pids = az.pool.getIdSlice(m.params);
            let i: usize = 0;
            while (i < pids.len) : (i += 1) {
                const p = az.pool.getParam(pids[i]);
                const pkind = SymbolKind{
                    Var: VarState{ ty: az.astTypeToSemaType(p.ty)?, kind: VarDeclKind.Let, is_mut: true, decl_span: p.ident.span },
                };
                az.define(az.pool.identText(az.source, p.ident), pkind, p.ident.span)?;
                az.symbol_map.put(spanKey(p.ident.span), pkind)?;
            }
            const ok = analyzeBlock(az, m.body)?;
            az.exitScope();
            return ok;
        },
        .Func => |fid| return analyzeFunc(az, fid),
        .Class => |cid| return analyzeClass(az, cid),
        .Trait => |tid| return analyzeTrait(az, tid),
        .Impl => |iid| return analyzeImpl(az, iid),
        .Enum => |eid| return analyzeEnum(az, eid),
        .TypeAlias => |ta_id| {
            const ta = az.pool.getTypeAlias(ta_id);
            if (az.strict_raii && !az.isInUnsafe()) checkStrictRaiiType(az, ta.target_ty, ta.span)?;
            az.type_aliases.put(az.pool.identText(az.source, ta.ident), az.astTypeToSemaType(ta.target_ty)?)?;
            return true;
        },
        .Fuzz => |fzid| {
            const f = az.pool.getFuzz(fzid);
            az.enterScope()?;
            const pty = if (f.param_type != NO_NODE) az.astTypeToSemaType(f.param_type)? else az.ty_pool.mkSlice(TY_U8)?;
            az.define(az.pool.strSlice(az.source, f.param_name), SymbolKind{
                Var: VarState{ ty: pty, kind: VarDeclKind.Const, decl_span: f.span },
            }, f.span)?;
            const ok = analyzeBlock(az, f.body)?;
            az.exitScope();
            return ok;
        },
        else => return true,
    }
}

pub fn analyzeFunc(az: *Analyzer, fn_id: FuncId): RaiiColError!bool {
    const f = az.pool.getFunc(fn_id);
    if (!validateMetaItems(az, f.meta, "function")?) return false;
    const pids = az.pool.getIdSlice(f.params);
    let pi: usize = 0;
    while (pi < pids.len) : (pi += 1) {
        if (!validateMetaItems(az, az.pool.getParam(pids[pi]).meta, "param")?) return false;
    }

    * = az.registerFuncFromAst(fn_id)?;

    let added_bounds = ManagedVec<SemaStr>.init(az.alloc);
    pushGenericBounds(az, f.generic_params, &added_bounds)?;

    const old_async = az.current_fn_is_async;
    const old_unsafe = az.current_fn_is_unsafe;
    const old_ret = az.current_return_ty;
    const old_try = az.try_depth;
    let old_uninit = cloneStringSet(az.alloc, &az.uninit_vars)?;
    let old_moved = cloneStringSet(az.alloc, &az.moved_vars)?;
    az.uninit_vars.clearRetainingCapacity();
    az.moved_vars.clearRetainingCapacity();

    az.current_fn_is_async = f.is_async;
    az.current_fn_is_unsafe = f.is_unsafe;
    az.current_return_ty = if (f.return_type != NO_NODE) az.astTypeToSemaType(f.return_type)? else NO_SEMA_TYPE;
    az.try_depth = 0;

    if (az.strict_raii && !az.isInUnsafe()) {
        let si: usize = 0;
        while (si < pids.len) : (si += 1) {
            const p = az.pool.getParam(pids[si]);
            checkStrictRaiiType(az, p.ty, p.span)?;
        }
        if (f.return_type != NO_NODE) checkStrictRaiiType(az, f.return_type, f.span)?;
    }

    az.enterScope()?;
    defineGenericParamsInScope(az, f.generic_params)?;
    az.pushFnParamScope()?;

    let ok = true;
    let pj: usize = 0;
    while (pj < pids.len) : (pj += 1) {
        const p = az.pool.getParam(pids[pj]);
        const pnm = az.pool.identText(az.source, p.ident);
        const pty = az.astTypeToSemaType(p.ty)?;

        if (f.is_async && p.ty != NO_NODE) {
            switch (az.pool.getType(p.ty)) {
                .Ref => |tid| {
                    const sym = az.pool.identText(az.source, tid);
                    const is_bare_pascal = sym.len > 1
                        && sym[0] >= 'A' && sym[0] <= 'Z'
                        && std.mem.indexOfScalar(u8, sym, '.') == null
                        && std.mem.indexOfScalar(u8, sym, '<') == null;
                    if (is_bare_pascal && !az.classes.contains(sym) && !az.traits.contains(sym)
                        && !az.type_aliases.contains(sym) && !az.active_generic_bounds.contains(sym)
                        && az.lookup(sym) == null && !isKnownAsyncBuiltinType(sym))
                    {
                        emitUndefinedSymbol(az, sym, tid.span)?;
                        ok = false;
                    }
                },
                else => {},
            }
        }
        if (!std.mem.startsWith(u8, pnm, "@\"") && isReservedWord(pnm)) {
            emitReservedIdent(az, pnm, p.ident.span, false)?;
            ok = false;
        }
        const is_mut_borrow = switch (az.ty_pool.get(pty)) {
            .BorrowType => |bt| bt.is_mut,
            else => false,
        };
        if (!p.is_mut && !is_mut_borrow && !std.mem.eql(u8, pnm, "_") && !std.mem.eql(u8, pnm, "this") && !std.mem.eql(u8, pnm, "self")) {
            az.addFnParam(pnm)?;
        }
        const pkind = SymbolKind{
            Var: VarState{ ty: pty, kind: VarDeclKind.Let, is_mut: p.is_mut || is_mut_borrow, is_param: true, decl_span: p.ident.span },
        };
        az.define(pnm, pkind, p.ident.span)?;
        az.symbol_map.put(spanKey(p.ident.span), pkind)?;
    }

    hoistInnerFuncs(az, f.body.body)?;
    const bcnt = f.body.body.len as usize;
    let bi: usize = 0;
    while (bi < bcnt) : (bi += 1) {
        const sid = az.pool.extra_ids.items[(f.body.body.start as usize) + bi];
        if (!analyzeStmt(az, sid)?) ok = false;
    }
    checkBlockNllBorrows(az, f.body.body)?;

    az.popFnParamScope();
    az.exitScope();
    popGenericBounds(az, &added_bounds);
    az.current_fn_is_async = old_async;
    az.current_fn_is_unsafe = old_unsafe;
    az.current_return_ty = old_ret;
    az.try_depth = old_try;
    restoreStringSet(&az.uninit_vars, &old_uninit)?;
    restoreStringSet(&az.moved_vars, &old_moved)?;
    return ok;
}

pub fn analyzeClass(az: *Analyzer, cls_id: ClassId): RaiiColError!bool {
    const c = az.pool.getClass(cls_id);
    const cname = az.pool.identText(az.source, c.ident);
    const target = if (c.is_ref) "struct" else "class";
    if (!validateMetaItems(az, c.meta, target)?) return false;

    const fids = az.pool.getIdSlice(c.fields);
    let fi: usize = 0;
    while (fi < fids.len) : (fi += 1) {
        const fld: Field = az.pool.getField(fids[fi]);
        if (!validateMetaItems(az, fld.meta, "field")?) return false;
    }
    const mids = az.pool.getIdSlice(c.methods);
    let mi: usize = 0;
    while (mi < mids.len) : (mi += 1) {
        const m = az.pool.getFunc(mids[mi]);
        if (!validateMetaItems(az, m.meta, "method")?) return false;
        const mpids = az.pool.getIdSlice(m.params);
        let pi: usize = 0;
        while (pi < mpids.len) : (pi += 1) {
            if (!validateMetaItems(az, az.pool.getParam(mpids[pi]).meta, "param")?) return false;
        }
    }

    // Verify all declared `implements` traits have required methods implemented
    const imp_ids = az.pool.getIdSlice(c.implements);
    let ii: usize = 0;
    while (ii < imp_ids.len) : (ii += 1) {
        const tname = az.pool.identText(az.source, az.pool.getIdent(imp_ids[ii]));
        if (tidx := az.traits.get(tname)) {
            const tr = az.trait_infos.items[tidx as usize];
            const req = az.ty_pool.getStrList(tr.required_methods);
            let ri: usize = 0;
            while (ri < req.len) : (ri += 1) {
                const req_name = az.ty_pool.strSlice(req[ri]);
                let has_m = false;
                let mj: usize = 0;
                while (mj < mids.len) : (mj += 1) {
                    if (std.mem.eql(u8, az.pool.identText(az.source, az.pool.getFunc(mids[mj]).ident), req_name)) {
                        has_m = true;
                        break;
                    }
                }
                if (!has_m) {
                    let imi: usize = 0;
                    while (imi < az.impls.len) : (imi += 1) {
                        const imp_info = az.impls.items[imi];
                        if (std.mem.eql(u8, az.ty_pool.strSlice(imp_info.trait_name), tname)
                            && std.mem.eql(u8, az.ty_pool.strSlice(imp_info.target_name), cname))
                        {
                            const ims = az.ty_pool.getStrList(imp_info.method_names);
                            let k: usize = 0;
                            while (k < ims.len) : (k += 1) {
                                if (std.mem.eql(u8, az.ty_pool.strSlice(ims[k]), req_name)) { has_m = true; break; }
                            }
                            if (has_m) break;
                        }
                    }
                }
                if (!has_m) {
                    emitTraitMissingMethod(az, cname, tname, req_name, c.ident.span)?;
                    return false;
                }
            }
        }
    }

    let added_cls_bounds = ManagedVec<SemaStr>.init(az.alloc);
    pushGenericBounds(az, c.generic_params, &added_cls_bounds)?;

    const old_class = az.current_class;
    az.current_class = az.ty_pool.internStr(cname)?;

    if (az.strict_raii && !az.isInUnsafe()) {
        let fj: usize = 0;
        while (fj < fids.len) : (fj += 1) {
            const fld: Field = az.pool.getField(fids[fj]);
            checkStrictRaiiType(az, fld.ty, fld.span)?;
        }
    }

    const ez_ids = az.pool.getIdSlice(c.extra_zig);
    let zi: usize = 0;
    while (zi < ez_ids.len) : (zi += 1) {
        registerZigSymbols(az, az.pool.strSlice(az.source, az.pool.getStr(ez_ids[zi])))?;
    }

    const nc_ids = az.pool.getIdSlice(c.nested_classes);
    let nci: usize = 0;
    while (nci < nc_ids.len) : (nci += 1) {
        * = az.registerClassFromAst(nc_ids[nci])?;
    }

    let ok = true;
    let mk: usize = 0;
    while (mk < mids.len) : (mk += 1) {
        if (!analyzeClassMethod(az, cls_id, mids[mk])?) ok = false;
    }

    popGenericBounds(az, &added_cls_bounds);
    az.current_class = old_class;
    return ok;
}

fn analyzeClassMethod(az: *Analyzer, cls_id: ClassId, fn_id: FuncId): RaiiColError!bool {
    const c = az.pool.getClass(cls_id);
    const cname = az.pool.identText(az.source, c.ident);
    const m = az.pool.getFunc(fn_id);
    const mname = az.pool.identText(az.source, m.ident);

    let added_m_bounds = ManagedVec<SemaStr>.init(az.alloc);
    pushGenericBounds(az, m.generic_params, &added_m_bounds)?;

    const old_async = az.current_fn_is_async;
    const old_unsafe = az.current_fn_is_unsafe;
    const old_method_mut = az.current_method_is_mut;
    const old_val_recv = az.current_method_is_value_receiver;
    const old_ret = az.current_return_ty;
    const old_try = az.try_depth;
    let old_uninit = cloneStringSet(az.alloc, &az.uninit_vars)?;
    let old_moved = cloneStringSet(az.alloc, &az.moved_vars)?;
    az.uninit_vars.clearRetainingCapacity();
    az.moved_vars.clearRetainingCapacity();

    az.current_fn_is_async = m.is_async;
    az.current_fn_is_unsafe = m.is_unsafe;

    const pids = az.pool.getIdSlice(m.params);
    if (az.strict_raii && !az.isInUnsafe()) {
        let si: usize = 0;
        while (si < pids.len) : (si += 1) {
            const p = az.pool.getParam(pids[si]);
            checkStrictRaiiType(az, p.ty, p.span)?;
        }
        if (m.return_type != NO_NODE) checkStrictRaiiType(az, m.return_type, m.span)?;
    }

    az.enterScope()?;
    defineGenericParamsInScope(az, c.generic_params)?;
    defineGenericParamsInScope(az, m.generic_params)?;

    const self_ty = az.ty_pool.mkRef(cname)?;
    az.define("this", SymbolKind{ Var: VarState{ ty: self_ty, kind: VarDeclKind.Let, decl_span: c.ident.span } }, c.ident.span)?;
    az.define("_", SymbolKind{ Var: VarState{ ty: self_ty, kind: VarDeclKind.Let, decl_span: c.ident.span } }, c.ident.span)?;

    // Define fields & methods from class hierarchy for omitted `_.` calls
    let cur_cls_name: []const u8 = cname;
    let hops: usize = 0;
    while (hops < 32 && cur_cls_name.len > 0) : (hops += 1) {
        if (ci := az.classes.get(cur_cls_name)) {
            const info = az.class_infos.items[ci as usize];
            const flds = az.ty_pool.getFieldList(info.fields);
            let fi: usize = 0;
            while (fi < flds.len) : (fi += 1) {
                az.define(az.ty_pool.strSlice(flds[fi].name), SymbolKind{
                    Var: VarState{ ty: flds[fi].ty, kind: VarDeclKind.Let, decl_span: flds[fi].span },
                }, flds[fi].span)?;
            }
            if (info.class_id != NO_NODE) {
                const cur_cls = az.pool.getClass(info.class_id);
                const cmids = az.pool.getIdSlice(cur_cls.methods);
                let cmi: usize = 0;
                while (cmi < cmids.len) : (cmi += 1) {
                    const cm = az.pool.getFunc(cmids[cmi]);
                    const cm_name = az.pool.identText(az.source, cm.ident);
                    const cmpids = az.pool.getIdSlice(cm.params);
                    let ptys = ManagedVec<SemaTypeId>.init(az.alloc);
                    let pi: usize = 0;
                    while (pi < cmpids.len) : (pi += 1) {
                        const p = az.pool.getParam(cmpids[pi]);
                        const pnm = az.pool.identText(az.source, p.ident);
                        if (!std.mem.eql(u8, pnm, "this") && !std.mem.eql(u8, pnm, "_") && !std.mem.eql(u8, pnm, "self")) {
                            ptys.push(az.astTypeToSemaType(p.ty)?)?;
                        }
                    }
                    const fidx = az.func_sigs.len as u32;
                    az.func_sigs.push(FuncSig{
                        name: az.ty_pool.internStr(cm_name)?,
                        func_id: cmids[cmi],
                        params: az.ty_pool.pushTypeList(ptys.asSlice())?,
                        ret: if (cm.return_type != NO_NODE) az.astTypeToSemaType(cm.return_type)? else NO_SEMA_TYPE,
                        is_async: cm.is_async,
                        is_unsafe: cm.is_unsafe,
                        is_static: cm.is_static,
                        is_pub: cm.is_pub,
                        span: cm.span,
                    })?;
                    az.define(cm_name, SymbolKind{ Func: fidx }, cm.ident.span)?;
                }
            }
            cur_cls_name = if (!info.extends.isEmpty()) az.ty_pool.strSlice(info.extends) else "";
        } else {
            break;
        }
    }

    // Determine receiver mutability + E0123 check for redundant read-only `_`
    let has_mut_recv = false;
    let ok = true;
    let pi: usize = 0;
    while (pi < pids.len) : (pi += 1) {
        const p = az.pool.getParam(pids[pi]);
        const pnm = az.pool.identText(az.source, p.ident);
        const pty = az.astTypeToSemaType(p.ty)?;
        const is_mut_borrow = switch (az.ty_pool.get(pty)) {
            .BorrowType => |bt| bt.is_mut,
            else => false,
        };
        if (std.mem.eql(u8, pnm, "_") || std.mem.eql(u8, pnm, "this")) {
            if (p.is_mut || is_mut_borrow) {
                has_mut_recv = true;
            } else if (std.mem.eql(u8, pnm, "_") && !m.is_static) {
                emitRedundantReadOnlyReceiver(az, p.ident.span)?;
                ok = false;
            }
        }
    }

    const is_mut_method = !m.is_static && (std.mem.eql(u8, mname, "init")
        || std.mem.eql(u8, mname, "release")
        || std.mem.eql(u8, mname, "__cp_deinit")
        || std.mem.eql(u8, mname, "__cp_errdeinit")
        || std.mem.eql(u8, mname, "__super_init")
        || std.mem.eql(u8, mname, "__super_release")
        || has_mut_recv);

    az.current_method_is_mut = is_mut_method;
    az.current_method_is_value_receiver = !m.is_static && !is_mut_method;
    az.current_return_ty = if (m.return_type != NO_NODE) az.astTypeToSemaType(m.return_type)? else NO_SEMA_TYPE;
    az.try_depth = 0;

    az.pushFnParamScope()?;
    let pj: usize = 0;
    while (pj < pids.len) : (pj += 1) {
        const p = az.pool.getParam(pids[pj]);
        const pnm = az.pool.identText(az.source, p.ident);
        const pty = az.astTypeToSemaType(p.ty)?;
        if (!std.mem.startsWith(u8, pnm, "@\"") && isReservedWord(pnm)) {
            emitReservedIdent(az, pnm, p.ident.span, false)?;
            ok = false;
        }
        const is_mut_borrow = switch (az.ty_pool.get(pty)) {
            .BorrowType => |bt| bt.is_mut,
            else => false,
        };
        if (!p.is_mut && !is_mut_borrow && !std.mem.eql(u8, pnm, "_") && !std.mem.eql(u8, pnm, "this") && !std.mem.eql(u8, pnm, "self")) {
            az.addFnParam(pnm)?;
        }
        if (std.mem.eql(u8, pnm, "this") || std.mem.eql(u8, pnm, "_")) {
            const rty = if (p.ty != NO_NODE) pty else self_ty;
            const pkind = SymbolKind{ Var: VarState{ ty: rty, kind: VarDeclKind.Let, is_mut: p.is_mut || is_mut_borrow, decl_span: p.ident.span } };
            az.define(pnm, pkind, p.ident.span)?;
            az.symbol_map.put(spanKey(p.ident.span), pkind)?;
        }
    }

    az.enterScope()?;
    let pk: usize = 0;
    while (pk < pids.len) : (pk += 1) {
        const p = az.pool.getParam(pids[pk]);
        const pnm = az.pool.identText(az.source, p.ident);
        if (!std.mem.eql(u8, pnm, "this") && !std.mem.eql(u8, pnm, "_")) {
            const pty = az.astTypeToSemaType(p.ty)?;
            const pkind = SymbolKind{ Var: VarState{ ty: pty, kind: VarDeclKind.Let, is_mut: p.is_mut, is_param: true, decl_span: p.ident.span } };
            az.define(pnm, pkind, p.ident.span)?;
            az.symbol_map.put(spanKey(p.ident.span), pkind)?;
        }
    }

    const bcnt = m.body.body.len as usize;
    let bi: usize = 0;
    while (bi < bcnt) : (bi += 1) {
        const sid = az.pool.extra_ids.items[(m.body.body.start as usize) + bi];
        if (!analyzeStmt(az, sid)?) ok = false;
    }
    checkBlockNllBorrows(az, m.body.body)?;

    az.exitScope();
    az.popFnParamScope();
    az.exitScope();
    popGenericBounds(az, &added_m_bounds);
    az.current_fn_is_async = old_async;
    az.current_fn_is_unsafe = old_unsafe;
    az.current_method_is_mut = old_method_mut;
    az.current_method_is_value_receiver = old_val_recv;
    az.current_return_ty = old_ret;
    az.try_depth = old_try;
    restoreStringSet(&az.uninit_vars, &old_uninit)?;
    restoreStringSet(&az.moved_vars, &old_moved)?;
    return ok;
}

pub fn analyzeTrait(az: *Analyzer, tr_id: TraitDeclId): RaiiColError!bool {
    const t = az.pool.getTrait(tr_id);
    return validateMetaItems(az, t.meta, "trait");
}

pub fn analyzeImpl(az: *Analyzer, imp_id: ImplDeclId): RaiiColError!bool {
    const imp = az.pool.getImpl(imp_id);
    if (!validateMetaItems(az, imp.meta, "impl")?) return false;
    const tname = az.pool.identText(az.source, imp.target_name);
    const mids = az.pool.getIdSlice(imp.methods);
    let ok = true;
    let i: usize = 0;
    while (i < mids.len) : (i += 1) {
        if (cidx := az.classes.get(tname)) {
            const info = az.class_infos.items[cidx as usize];
            if (info.class_id != NO_NODE) {
                if (!analyzeClassMethod(az, info.class_id, mids[i])?) ok = false;
                continue;
            }
        }
        if (!analyzeFunc(az, mids[i])?) ok = false;
    }
    return ok;
}

pub fn analyzeEnum(az: *Analyzer, en_id: EnumDeclId): RaiiColError!bool {
    const e = az.pool.getEnum(en_id);
    if (!validateMetaItems(az, e.meta, "enum")?) return false;
    const ename = az.pool.identText(az.source, e.ident);
    const mids = az.pool.getIdSlice(e.methods);
    let ok = true;
    let i: usize = 0;
    while (i < mids.len) : (i += 1) {
        const m = az.pool.getFunc(mids[i]);
        if (!validateMetaItems(az, m.meta, "method")?) { ok = false; continue; }
        const old_async = az.current_fn_is_async;
        const old_unsafe = az.current_fn_is_unsafe;
        const old_ret = az.current_return_ty;
        let old_moved = cloneStringSet(az.alloc, &az.moved_vars)?;
        az.moved_vars.clearRetainingCapacity();

        az.current_fn_is_async = m.is_async;
        az.current_fn_is_unsafe = m.is_unsafe;
        az.current_return_ty = if (m.return_type != NO_NODE) az.astTypeToSemaType(m.return_type)? else NO_SEMA_TYPE;

        const pids = az.pool.getIdSlice(m.params);
        if (az.strict_raii && !az.isInUnsafe()) {
            let si: usize = 0;
            while (si < pids.len) : (si += 1) { checkStrictRaiiType(az, az.pool.getParam(pids[si]).ty, az.pool.getParam(pids[si]).span)?; }
            if (m.return_type != NO_NODE) checkStrictRaiiType(az, m.return_type, m.span)?;
        }

        az.enterScope()?;
        const self_ty = az.ty_pool.mkRef(ename)?;
        az.define("this", SymbolKind{ Var: VarState{ ty: self_ty, kind: VarDeclKind.Let, decl_span: e.ident.span } }, e.ident.span)?;
        az.define("_", SymbolKind{ Var: VarState{ ty: self_ty, kind: VarDeclKind.Let, decl_span: e.ident.span } }, e.ident.span)?;
        az.define("self", SymbolKind{ Var: VarState{ ty: self_ty, kind: VarDeclKind.Let, decl_span: e.ident.span } }, e.ident.span)?;

        let pi: usize = 0;
        while (pi < pids.len) : (pi += 1) {
            const p = az.pool.getParam(pids[pi]);
            const pnm = az.pool.identText(az.source, p.ident);
            if (!std.mem.eql(u8, pnm, "this") && !std.mem.eql(u8, pnm, "_") && !std.mem.eql(u8, pnm, "self")) {
                az.define(pnm, SymbolKind{ Var: VarState{ ty: az.astTypeToSemaType(p.ty)?, kind: VarDeclKind.Let, decl_span: p.ident.span } }, p.ident.span)?;
            }
        }
        if (!analyzeBlock(az, m.body)?) ok = false;
        az.exitScope();

        restoreStringSet(&az.moved_vars, &old_moved)?;
        az.current_fn_is_async = old_async;
        az.current_fn_is_unsafe = old_unsafe;
        az.current_return_ty = old_ret;
    }
    return ok;
}

// ============================================================================
// Match & For Pattern Binding (1:1 parity with bottom of `decl.rs`)
// ============================================================================

fn isVarDefinedInCurrentScope(az: *Analyzer, name: []const u8): bool {
    const depth = az.currentScopeDepth();
    if (depth == 0) {
        if (gidx := az.global_symbols.get(name)) {
            return az.scope_entries.items[gidx as usize].kind == .Var;
        }
        return false;
    }
    const frame = az.scopes.items[depth as usize];
    let i: usize = frame.sym_start as usize;
    while (i < az.scope_entries.len) : (i += 1) {
        if (std.mem.eql(u8, az.ty_pool.strSlice(az.scope_entries.items[i].name), name)
            && az.scope_entries.items[i].kind == .Var)
        {
            return true;
        }
    }
    return false;
}

pub fn bindMatchPattern(az: *Analyzer, pat_id: PatternId): RaiiColError!bool {
    if (pat_id == NO_NODE) return true;
    switch (az.pool.getPattern(pat_id)) {
        .Ident => |id| {
            const nm = az.pool.identText(az.source, id);
            if (isVarDefinedInCurrentScope(az, nm)) {
                emitDuplicateVarDecl(az, nm, id.span)?;
                return false;
            }
            az.define(nm, SymbolKind{ Var: VarState{ ty: TY_ANY, kind: VarDeclKind.Let, is_mut: true, decl_span: id.span } }, id.span)?;
            return true;
        },
        .Err => |inner| return bindMatchPattern(az, inner),
        .Enum => |epid| {
            const ep = az.pool.getEnumPattern(epid);
            if (tps := ep.tuple_pats) {
                const tids = az.pool.getIdSlice(tps);
                let i: usize = 0;
                while (i < tids.len) : (i += 1) { if (!bindMatchPattern(az, tids[i])?) return false; }
            }
            if (fs := ep.fields) {
                const fids = az.pool.getIdSlice(fs);
                let i: usize = 0;
                while (i < fids.len) : (i += 1) {
                    const p = az.pool.getObjectPatProp(fids[i]);
                    if (p.val != NO_NODE) {
                        if (!bindMatchPattern(az, p.val)?) return false;
                    } else {
                        const knm = az.pool.identText(az.source, p.key);
                        if (isVarDefinedInCurrentScope(az, knm)) {
                            emitDuplicateVarDecl(az, knm, p.key.span)?;
                            return false;
                        }
                        az.define(knm, SymbolKind{ Var: VarState{ ty: TY_ANY, kind: VarDeclKind.Let, is_mut: true, decl_span: p.key.span } }, p.key.span)?;
                    }
                }
            }
            return true;
        },
        .Tuple => |r| return bindPatSeq(az, r),
        .Array => |r| return bindPatSeq(az, r),
        .Rest => |inner| return bindMatchPattern(az, inner),
        .Or => |r| {
            const ids = az.pool.getIdSlice(r);
            const depth = az.currentScopeDepth();
            const base_len = az.scope_entries.len;
            let seen_names = ManagedStringMap<Span>.init(az.alloc);
            let i: usize = 0;
            while (i < ids.len) : (i += 1) {
                az.scope_entries.truncate(base_len);
                if (!bindMatchPattern(az, ids[i])?) return false;
                let k: usize = base_len;
                while (k < az.scope_entries.len) : (k += 1) {
                    const nm = az.ty_pool.strSlice(az.scope_entries.items[k].name);
                    seen_names.put(nm, az.scope_entries.items[k].span)?;
                }
            }
            az.scope_entries.truncate(base_len);
            * = depth;
            const sc = seen_names.slotCount();
            let si: usize = 0;
            while (si < sc) : (si += 1) {
                if (seen_names.isOccupied(si)) {
                    const sp = seen_names.valueAt(si);
                    az.define(seen_names.keyAt(si), SymbolKind{ Var: VarState{ ty: TY_ANY, kind: VarDeclKind.Let, is_mut: true, decl_span: sp } }, sp)?;
                }
            }
            return true;
        },
        .Object => |r| {
            const props = az.pool.getIdSlice(r);
            let rest_cnt: usize = 0;
            let i: usize = 0;
            while (i < props.len) : (i += 1) { if (az.pool.getObjectPatProp(props[i]).is_rest) rest_cnt += 1; }
            if (rest_cnt > 1) { emitMultipleRestInPattern(az, Span.empty())?; return false; }
            let j: usize = 0;
            while (j < props.len) : (j += 1) {
                const p = az.pool.getObjectPatProp(props[j]);
                const knm = az.pool.identText(az.source, p.key);
                if (std.mem.eql(u8, knm, "*")) continue;
                if (p.val != NO_NODE) {
                    if (!bindMatchPattern(az, p.val)?) return false;
                } else {
                    if (isVarDefinedInCurrentScope(az, knm)) { emitDuplicateVarDecl(az, knm, p.key.span)?; return false; }
                    az.define(knm, SymbolKind{ Var: VarState{ ty: TY_ANY, kind: VarDeclKind.Let, is_mut: true, decl_span: p.key.span } }, p.key.span)?;
                }
            }
            return true;
        },
        .Binding => |bp| {
            const nm = az.pool.identText(az.source, bp.ident);
            if (isVarDefinedInCurrentScope(az, nm)) { emitDuplicateVarDecl(az, nm, bp.ident.span)?; return false; }
            az.define(nm, SymbolKind{ Var: VarState{ ty: TY_ANY, kind: VarDeclKind.Let, is_mut: true, decl_span: bp.ident.span } }, bp.ident.span)?;
            return bindMatchPattern(az, bp.subpat);
        },
        .TypeMatch => |tm| {
            const nm = az.pool.identText(az.source, tm.ident);
            if (isVarDefinedInCurrentScope(az, nm)) { emitDuplicateVarDecl(az, nm, tm.ident.span)?; return false; }
            const pty = az.astTypeToSemaType(tm.ty)?;
            az.define(nm, SymbolKind{ Var: VarState{ ty: pty, kind: VarDeclKind.Let, is_mut: true, decl_span: tm.ident.span } }, tm.ident.span)?;
            return true;
        },
        else => return true,
    }
}

fn bindPatSeq(az: *Analyzer, range: IdRange): RaiiColError!bool {
    const els = az.pool.getIdSlice(range);
    let rest_cnt: usize = 0;
    let i: usize = 0;
    while (i < els.len) : (i += 1) { if (az.pool.getPattern(els[i]) == .Rest) rest_cnt += 1; }
    if (rest_cnt > 1) { emitMultipleRestInPattern(az, Span.empty())?; return false; }
    let j: usize = 0;
    while (j < els.len) : (j += 1) { if (!bindMatchPattern(az, els[j])?) return false; }
    return true;
}

pub fn bindForPattern(az: *Analyzer, pat_id: PatternId, elem_ty: SemaTypeId): RaiiColError!bool {
    if (pat_id == NO_NODE) return true;
    switch (az.pool.getPattern(pat_id)) {
        .Ident => |id| {
            const nm = az.pool.identText(az.source, id);
            if (isVarDefinedInCurrentScope(az, nm)) { emitDuplicateVarDecl(az, nm, id.span)?; return false; }
            az.define(nm, SymbolKind{ Var: VarState{ ty: elem_ty, kind: VarDeclKind.Let, is_mut: true, decl_span: id.span } }, id.span)?;
            return true;
        },
        .Tuple => |r| return bindForSeq(az, r),
        .Array => |r| return bindForSeq(az, r),
        .Rest => |inner| return bindForPattern(az, inner, az.ty_pool.mkSlice(TY_ANY)?),
        .Object => |r| {
            const props = az.pool.getIdSlice(r);
            let rest_cnt: usize = 0;
            let i: usize = 0;
            while (i < props.len) : (i += 1) { if (az.pool.getObjectPatProp(props[i]).is_rest) rest_cnt += 1; }
            if (rest_cnt > 1) { emitMultipleRestInPattern(az, Span.empty())?; return false; }
            let j: usize = 0;
            while (j < props.len) : (j += 1) {
                const p = az.pool.getObjectPatProp(props[j]);
                const knm = az.pool.identText(az.source, p.key);
                if (std.mem.eql(u8, knm, "*")) continue;
                if (p.val != NO_NODE) {
                    if (!bindForPattern(az, p.val, TY_ANY)?) return false;
                } else {
                    if (isVarDefinedInCurrentScope(az, knm)) { emitDuplicateVarDecl(az, knm, p.key.span)?; return false; }
                    az.define(knm, SymbolKind{ Var: VarState{ ty: TY_ANY, kind: VarDeclKind.Let, is_mut: true, decl_span: p.key.span } }, p.key.span)?;
                }
            }
            return true;
        },
        else => return bindMatchPattern(az, pat_id),
    }
}

fn bindForSeq(az: *Analyzer, range: IdRange): RaiiColError!bool {
    const els = az.pool.getIdSlice(range);
    let rest_cnt: usize = 0;
    let i: usize = 0;
    while (i < els.len) : (i += 1) { if (az.pool.getPattern(els[i]) == .Rest) rest_cnt += 1; }
    if (rest_cnt > 1) { emitMultipleRestInPattern(az, Span.empty())?; return false; }
    let j: usize = 0;
    while (j < els.len) : (j += 1) { if (!bindForPattern(az, els[j], TY_ANY)?) return false; }
    return true;
}
