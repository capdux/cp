// cpc_cp/src/modular_meta.cp
// Cross-file imported environment collector, transitive type/RAII/enum/error-set
// metadata BFS (`collectTransitiveTypeMetadata`), Codegen/Analyzer metadata injection,
// and single-file `--lib` cross-file metadata loader (`populateLibModeImportedMetadata`).

import std from "std";
import { OwnedBytes, ManagedVec, ManagedStringMap, RaiiColError } from "cap:col";
import { NO_NODE } from "./span.cp";
import { StrSlice } from "./diagnostic.cp";
import {
    IdRange, Module, DeclId, ClassId, ErrorSetDeclId, VarDeclId, VarDeclKind,
    TypeId, ErrorType,
} from "./ast.cp";
import { AstPool } from "./ast_pool.cp";
import {
    StringList, canonicalizePath, resolveSourcePath, isCapHubSource,
    extractTopLevelZigPubNames,
} from "./resolver.cp";
import { Codegen } from "./codegen/state.cp";
import { Analyzer } from "./sema/state.cp";
import { ParsedModuleCache } from "./modular_pool.cp";

// ============================================================================
// Cross-File Imported Environment (`ImportedEnv`) & Metadata Collectors
// ============================================================================

pub struct ModularDeclRef {
    pub decl_id: DeclId = NO_NODE,
    pub alias_name: StrSlice = StrSlice{},
}

pub struct ModularVarRef {
    pub var_id: VarDeclId = NO_NODE,
    pub alias_name: StrSlice = StrSlice{},
}

pub struct ImportedEnv {
    pub decls: ManagedVec<ModularDeclRef>,
    pub vars: ManagedVec<ModularVarRef>,
    pub zig_globals: StringList,
    pub extra_error_sets: ManagedVec<ErrorSetDeclId>,
    pub str_pool: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator): ImportedEnv {
        return ImportedEnv{
            decls: ManagedVec<ModularDeclRef>.init(alloc),
            vars: ManagedVec<ModularVarRef>.init(alloc),
            zig_globals: StringList.init(alloc),
            extra_error_sets: ManagedVec<ErrorSetDeclId>.init(alloc),
            str_pool: OwnedBytes.init(alloc),
        };
    }

    ~init() {
        _.decls.~init();
        _.vars.~init();
        _.zig_globals.~init();
        _.extra_error_sets.~init();
        _.str_pool.~init();
    }

    pub fn internAlias(*_, name: []const u8): RaiiColError!StrSlice {
        if (name.len == 0) return StrSlice{};
        const start = _.str_pool.len as u32;
        _.str_pool.appendSlice(name)?;
        return StrSlice{ start: start, len: name.len as u32 };
    }

    pub fn aliasText(sl: StrSlice): []const u8 {
        return sl.slice(_.str_pool.asSlice());
    }

    pub fn pushDecl(*_, decl_id: DeclId, alias: []const u8): RaiiColError!void {
        const sl = _.internAlias(alias)?;
        _.decls.push(ModularDeclRef{ decl_id: decl_id, alias_name: sl })?;
    }

    pub fn pushVar(*_, var_id: VarDeclId, alias: []const u8): RaiiColError!void {
        const sl = _.internAlias(alias)?;
        _.vars.push(ModularVarRef{ var_id: var_id, alias_name: sl })?;
    }
}

pub fn declNameInPool(pool: &AstPool, source: []const u8, decl_id: DeclId): ([]const u8)? {
    if (decl_id == NO_NODE) return null;
    return switch (pool.getDecl(decl_id)) {
        .Func => |fid| pool.identText(source, pool.getFunc(fid).ident),
        .Class => |cid| pool.identText(source, pool.getClass(cid).ident),
        .Enum => |eid| pool.identText(source, pool.getEnum(eid).ident),
        .Trait => |tid| pool.identText(source, pool.getTrait(tid).ident),
        .ErrorSet => |esid| pool.identText(source, pool.getErrorSet(esid).ident),
        .TypeAlias => |taid| pool.identText(source, pool.getTypeAlias(taid).ident),
        .Dec => |did| pool.identText(source, pool.getDecDef(did).ident),
        .Macro => |mid| pool.identText(source, pool.getMacroDef(mid).ident),
        .Meta => |mid| pool.identText(source, pool.getMetaDef(mid).ident),
        else => null,
    };
}

pub fn isTypeLevelDecl(pool: &AstPool, decl_id: DeclId): bool {
    if (decl_id == NO_NODE) return false;
    return switch (pool.getDecl(decl_id)) {
        .Class, .Enum, .TypeAlias, .ErrorSet, .Trait => true,
        else => false,
    };
}

fn isTypeRefDelimiter(b: u8): bool {
    return b == '<' || b == '>' || b == '(' || b == ')' || b == ',' || b == ' '
        || b == '\t' || b == ':' || b == '?' || b == '!' || b == '*' || b == '&'
        || b == '[' || b == ']';
}

fn isBuiltinTypeRefTok(tok: []const u8): bool {
    if (tok.len == 0) return true;
    if (std.mem.indexOfScalar(u8, tok, '.') != null) return true;
    const builtins: [36]([]const u8) = [
        "u8", "i8", "u16", "i16", "i32", "u32", "i64", "u64",
        "i128", "u128", "isize", "usize", "f16", "f32", "f64", "f80",
        "f128", "bool", "void", "string", "any", "anytype", "anyerror", "anyopaque",
        "type", "Self", "this", "const", "c_int", "c_uint", "c_short", "c_ushort",
        "c_long", "c_ulong", "c_char", "c_uchar",
    ];
    let bi: usize = 0;
    while (bi < builtins.len) : (bi += 1) {
        if (std.mem.eql(u8, tok, builtins[bi])) return true;
    }
    let all_digits = true;
    let i: usize = 0;
    while (i < tok.len) : (i += 1) {
        if (tok[i] < '0' || tok[i] > '9') {
            all_digits = false;
            break;
        }
    }
    return all_digits;
}

pub fn collectTypeRefsFromSym(sym: []const u8, out: *ManagedStringMap<u8>): RaiiColError!void {
    let i: usize = 0;
    while (i < sym.len) {
        while (i < sym.len && isTypeRefDelimiter(sym[i])) : (i += 1) {}
        if (i >= sym.len) break;
        const start = i;
        while (i < sym.len && !isTypeRefDelimiter(sym[i])) : (i += 1) {}
        const tok = sym[start..i];
        if (!isBuiltinTypeRefTok(tok)) {
            out.put(tok, 1)?;
        }
    }
}

pub fn collectTypeRefsFromErrorType(
    pool: &AstPool,
    source: []const u8,
    et: ErrorType,
    out: *ManagedStringMap<u8>,
): RaiiColError!void {
    switch (et) {
        .Named => |id| collectTypeRefsFromSym(pool.identText(source, id), out)?,
        .BoxDyn => |id| collectTypeRefsFromSym(pool.identText(source, id), out)?,
        .Union => |r| {
            const ids = pool.getIdSlice(r);
            let i: usize = 0;
            while (i < ids.len) : (i += 1) {
                collectTypeRefsFromSym(pool.identText(source, pool.getIdent(ids[i])), out)?;
            }
        },
        else => {},
    }
}

pub fn collectTypeRefsFromType(
    pool: &AstPool,
    source: []const u8,
    ty_id: TypeId,
    out: *ManagedStringMap<u8>,
): RaiiColError!void {
    if (ty_id == NO_NODE) return;
    switch (pool.getType(ty_id)) {
        .Ref => |id| collectTypeRefsFromSym(pool.identText(source, id), out)?,
        .BoxDyn => |id| collectTypeRefsFromSym(pool.identText(source, id), out)?,
        .BareDyn => |id| collectTypeRefsFromSym(pool.identText(source, id), out)?,
        .Array => |inner| collectTypeRefsFromType(pool, source, inner, out)?,
        .FixedArray => |fa| collectTypeRefsFromType(pool, source, fa.elem, out)?,
        .Set => |inner| collectTypeRefsFromType(pool, source, inner, out)?,
        .ErrorUnion => |inner| collectTypeRefsFromType(pool, source, inner, out)?,
        .Optional => |inner| collectTypeRefsFromType(pool, source, inner, out)?,
        .BorrowType => |bt| collectTypeRefsFromType(pool, source, bt.inner, out)?,
        .Shared => |inner| collectTypeRefsFromType(pool, source, inner, out)?,
        .RawPtr => |rp| collectTypeRefsFromType(pool, source, rp.inner, out)?,
        .ManyRawPtr => |inner| collectTypeRefsFromType(pool, source, inner, out)?,
        .CPtr => |inner| collectTypeRefsFromType(pool, source, inner, out)?,
        .SentinelPtr => |sp| collectTypeRefsFromType(pool, source, sp.inner, out)?,
        .SentinelSlice => |ss| collectTypeRefsFromType(pool, source, ss.inner, out)?,
        .Aligned => |al| collectTypeRefsFromType(pool, source, al.inner, out)?,
        .Map => |p| {
            collectTypeRefsFromType(pool, source, p.key, out)?;
            collectTypeRefsFromType(pool, source, p.val, out)?;
        },
        .Dict => |p| {
            collectTypeRefsFromType(pool, source, p.key, out)?;
            collectTypeRefsFromType(pool, source, p.val, out)?;
        },
        .Tuple => |r| {
            const ids = pool.getIdSlice(r);
            let i: usize = 0;
            while (i < ids.len) : (i += 1) {
                collectTypeRefsFromType(pool, source, ids[i], out)?;
            }
        },
        .Object => |r| {
            const ids = pool.getIdSlice(r);
            let i: usize = 0;
            while (i < ids.len) : (i += 1) {
                collectTypeRefsFromType(pool, source, pool.getField(ids[i]).ty, out)?;
            }
        },
        .Fn => |ft| {
            const pids = pool.getIdSlice(ft.params);
            let i: usize = 0;
            while (i < pids.len) : (i += 1) {
                collectTypeRefsFromType(pool, source, pids[i], out)?;
            }
            collectTypeRefsFromType(pool, source, ft.ret, out)?;
        },
        .CFn => |ft| {
            const pids = pool.getIdSlice(ft.params);
            let i: usize = 0;
            while (i < pids.len) : (i += 1) {
                collectTypeRefsFromType(pool, source, pids[i], out)?;
            }
            collectTypeRefsFromType(pool, source, ft.ret, out)?;
        },
        .ResultType => |rt| {
            collectTypeRefsFromType(pool, source, rt.ok_ty, out)?;
            collectTypeRefsFromErrorType(pool, source, rt.err_ty, out)?;
        },
        .Conditional => |ct| {
            collectTypeRefsFromType(pool, source, ct.then_ty, out)?;
            collectTypeRefsFromType(pool, source, ct.else_ty, out)?;
        },
        else => {},
    }
}

pub fn collectTypeRefsFromDecl(
    pool: &AstPool,
    source: []const u8,
    decl_id: DeclId,
    out: *ManagedStringMap<u8>,
): RaiiColError!void {
    if (decl_id == NO_NODE) return;
    switch (pool.getDecl(decl_id)) {
        .Func => |fid| {
            const f = pool.getFunc(fid);
            const pids = pool.getIdSlice(f.params);
            let i: usize = 0;
            while (i < pids.len) : (i += 1) {
                collectTypeRefsFromType(pool, source, pool.getParam(pids[i]).ty, out)?;
            }
            if (f.return_type != NO_NODE) collectTypeRefsFromType(pool, source, f.return_type, out)?;
        },
        .Class => |cid| {
            const c = pool.getClass(cid);
            const fids = pool.getIdSlice(c.fields);
            let i: usize = 0;
            while (i < fids.len) : (i += 1) {
                collectTypeRefsFromType(pool, source, pool.getField(fids[i]).ty, out)?;
            }
            const mids = pool.getIdSlice(c.methods);
            i = 0;
            while (i < mids.len) : (i += 1) {
                const m = pool.getFunc(mids[i]);
                const pids = pool.getIdSlice(m.params);
                let pi: usize = 0;
                while (pi < pids.len) : (pi += 1) {
                    collectTypeRefsFromType(pool, source, pool.getParam(pids[pi]).ty, out)?;
                }
                if (m.return_type != NO_NODE) collectTypeRefsFromType(pool, source, m.return_type, out)?;
            }
            const imps = pool.getIdSlice(c.implements);
            i = 0;
            while (i < imps.len) : (i += 1) {
                collectTypeRefsFromSym(pool.identText(source, pool.getIdent(imps[i])), out)?;
            }
            if (ext := c.extends) {
                collectTypeRefsFromSym(pool.identText(source, ext), out)?;
            }
            const ncs = pool.getIdSlice(c.nested_classes);
            i = 0;
            while (i < ncs.len) : (i += 1) {
                const nc = pool.getClass(ncs[i]);
                const nfids = pool.getIdSlice(nc.fields);
                let fi: usize = 0;
                while (fi < nfids.len) : (fi += 1) {
                    collectTypeRefsFromType(pool, source, pool.getField(nfids[fi]).ty, out)?;
                }
            }
        },
        .Enum => |eid| {
            const e = pool.getEnum(eid);
            if (e.tag_type != NO_NODE) collectTypeRefsFromType(pool, source, e.tag_type, out)?;
            const vids = pool.getIdSlice(e.variants);
            let i: usize = 0;
            while (i < vids.len) : (i += 1) {
                const v = pool.getEnumVariant(vids[i]);
                if (v.tuple_type != NO_NODE) collectTypeRefsFromType(pool, source, v.tuple_type, out)?;
                if (fr := v.fields) {
                    const fids = pool.getIdSlice(fr);
                    let fi: usize = 0;
                    while (fi < fids.len) : (fi += 1) {
                        collectTypeRefsFromType(pool, source, pool.getField(fids[fi]).ty, out)?;
                    }
                }
                if (fe := v.from_err) {
                    collectTypeRefsFromSym(pool.identText(source, fe), out)?;
                }
            }
            const mids = pool.getIdSlice(e.methods);
            i = 0;
            while (i < mids.len) : (i += 1) {
                const m = pool.getFunc(mids[i]);
                const pids = pool.getIdSlice(m.params);
                let pi: usize = 0;
                while (pi < pids.len) : (pi += 1) {
                    collectTypeRefsFromType(pool, source, pool.getParam(pids[pi]).ty, out)?;
                }
                if (m.return_type != NO_NODE) collectTypeRefsFromType(pool, source, m.return_type, out)?;
            }
        },
        .TypeAlias => |taid| {
            collectTypeRefsFromType(pool, source, pool.getTypeAlias(taid).target_ty, out)?;
        },
        .ErrorSet => |esid| {
            const uids = pool.getIdSlice(pool.getErrorSet(esid).unions);
            let i: usize = 0;
            while (i < uids.len) : (i += 1) {
                collectTypeRefsFromSym(pool.strSlice(source, pool.getStr(uids[i])), out)?;
            }
        },
        .Trait => |tid| {
            const mids = pool.getIdSlice(pool.getTrait(tid).methods);
            let i: usize = 0;
            while (i < mids.len) : (i += 1) {
                const m = pool.getMethodSig(mids[i]);
                const pids = pool.getIdSlice(m.params);
                let pi: usize = 0;
                while (pi < pids.len) : (pi += 1) {
                    collectTypeRefsFromType(pool, source, pool.getParam(pids[pi]).ty, out)?;
                }
                if (m.return_type != NO_NODE) collectTypeRefsFromType(pool, source, m.return_type, out)?;
            }
        },
        else => {},
    }
}

pub fn resolveCpEdge(
    alloc: std.mem.Allocator,
    from_abs: []const u8,
    source: []const u8,
    include_paths: []const ([]const u8),
): RaiiColError!OwnedBytes? {
    if (std.mem.eql(u8, source, "std") || std.mem.endsWith(u8, source, ".zig") || isCapHubSource(source)) {
        return null;
    }
    const res_opt = resolveSourcePath(alloc, from_abs, source, include_paths)?;
    if (p := res_opt) {
        return canonicalizePath(alloc, p.asSlice())?;
    }
    return null;
}

pub fn collectExportedEnvFromModule(
    alloc: std.mem.Allocator,
    target_abs: []const u8,
    wanted_names: (&ManagedStringMap<u8>)?,
    include_paths: []const ([]const u8),
    pool: *AstPool,
    cache: *ParsedModuleCache,
    visited: *ManagedStringMap<u8>,
    env: *ImportedEnv,
    err_out: *OwnedBytes,
): RaiiColError!void {
    let visit_key = OwnedBytes.init(alloc);
    visit_key.appendSlice(target_abs)?;
    if (w := wanted_names) {
        visit_key.appendByte('|')?;
        let slot: usize = 0;
        while (slot < w.slotCount()) : (slot += 1) {
            if (w.isOccupied(slot)) {
                visit_key.appendSlice(w.keyAt(slot))?;
                visit_key.appendByte(',')?;
            }
        }
    }
    if (visited.contains(visit_key.asSlice())) return;
    visited.put(visit_key.asSlice(), 1)?;

    const idx_opt = cache.getOrParse(pool, target_abs, err_out)?;
    if (idx_opt == null) return;
    const mod_idx = idx_opt.?;
    const mod = cache.getModule(mod_idx);
    const empty_src: []const u8 = "";

    const item_count = mod.body.len as usize;
    let i: usize = 0;
    while (i < item_count) : (i += 1) {
        const cur_item_id = pool.extra_ids.items[(mod.body.start as usize) + i];
        switch (pool.getItem(cur_item_id)) {
            .Decl => |did| {
                if (name := declNameInPool(pool, empty_src, did)) {
                    let allowed = if (w := wanted_names) w.contains(name) else true;
                    if (allowed && wanted_names == null) {
                        switch (pool.getDecl(did)) {
                            .Func => |fid| {
                                if (!pool.getFunc(fid).is_pub) allowed = false;
                            },
                            else => {},
                        }
                    }
                    if (allowed) {
                        env.pushDecl(did, "")?;
                    } else {
                        switch (pool.getDecl(did)) {
                            .ErrorSet => |esid| env.extra_error_sets.push(esid)?,
                            else => {},
                        }
                    }
                }
            },
            .Stmt => |sid| {
                switch (pool.getStmt(sid)) {
                    .Var => |vid| {
                        const v = pool.getVarDecl(vid);
                        if (v.pat != NO_NODE) {
                            switch (pool.getPattern(v.pat)) {
                                .Ident => |id| {
                                    const vname = pool.identText(empty_src, id);
                                    const allowed = if (w := wanted_names) w.contains(vname) else true;
                                    if (allowed) env.pushVar(vid, "")?;
                                },
                                else => {},
                            }
                        }
                    },
                    .Expr => |eid| {
                        if (eid != NO_NODE) {
                            switch (pool.getExpr(eid)) {
                                .Zig => |z| {
                                    const znames = extractTopLevelZigPubNames(alloc, pool.strSlice(empty_src, z.code))?;
                                    let zi: usize = 0;
                                    while (zi < znames.count()) : (zi += 1) {
                                        const zn = znames.get(zi);
                                        const allowed = if (w := wanted_names) w.contains(zn) else true;
                                        if (allowed) * = env.zig_globals.pushUnique(zn)?;
                                    }
                                },
                                else => {},
                            }
                        }
                    },
                    else => {},
                }
            },
            .Export => |ex_id| {
                const exp = pool.getExport(ex_id);
                if (src_ref := exp.source) {
                    const src = pool.strSlice(empty_src, src_ref);
                    const sub_opt = resolveCpEdge(alloc, target_abs, src, include_paths)?;
                    if (sub_abs := sub_opt) {
                        const spec_count = exp.specifiers.len as usize;
                        if (spec_count == 0) {
                            collectExportedEnvFromModule(
                                alloc, sub_abs.asSlice(), wanted_names, include_paths,
                                pool, cache, visited, env, err_out,
                            )?;
                        } else {
                            let sub_wanted = ManagedStringMap<u8>.init(alloc);
                            let has_renames = false;
                            let si: usize = 0;
                            while (si < spec_count) : (si += 1) {
                                const sp = pool.getExportSpec(pool.extra_ids.items[(exp.specifiers.start as usize) + si]);
                                const ex_name = pool.identText(empty_src, sp.exported);
                                const lo_name = pool.identText(empty_src, sp.local);
                                const allowed = if (w := wanted_names) w.contains(ex_name) else true;
                                if (allowed) {
                                    sub_wanted.put(lo_name, 1)?;
                                    if (!std.mem.eql(u8, ex_name, lo_name)) has_renames = true;
                                }
                            }
                            if (sub_wanted.count() > 0) {
                                if (!has_renames) {
                                    collectExportedEnvFromModule(
                                        alloc, sub_abs.asSlice(), &sub_wanted, include_paths,
                                        pool, cache, visited, env, err_out,
                                    )?;
                                } else {
                                    let sub_env = ImportedEnv.init(alloc);
                                    let sub_vis = ManagedStringMap<u8>.init(alloc);
                                    collectExportedEnvFromModule(
                                        alloc, sub_abs.asSlice(), &sub_wanted, include_paths,
                                        pool, cache, &sub_vis, &sub_env, err_out,
                                    )?;
                                    let di: usize = 0;
                                    while (di < sub_env.decls.len) : (di += 1) {
                                        const dr = sub_env.decls.items[di];
                                        const orig = declNameInPool(pool, empty_src, dr.decl_id);
                                        if (orig_name := orig) {
                                            let matched = false;
                                            let sk: usize = 0;
                                            while (sk < spec_count) : (sk += 1) {
                                                const sp = pool.getExportSpec(pool.extra_ids.items[(exp.specifiers.start as usize) + sk]);
                                                const lo_n = pool.identText(empty_src, sp.local);
                                                const ex_n = pool.identText(empty_src, sp.exported);
                                                if (std.mem.eql(u8, lo_n, orig_name)) {
                                                    const allowed = if (w := wanted_names) w.contains(ex_n) else true;
                                                    if (allowed) {
                                                        matched = true;
                                                        env.pushDecl(dr.decl_id, if (std.mem.eql(u8, ex_n, orig_name)) "" else ex_n)?;
                                                    }
                                                }
                                            }
                                            if (!matched) env.pushDecl(dr.decl_id, sub_env.aliasText(dr.alias_name))?;
                                        }
                                    }
                                    let vi: usize = 0;
                                    while (vi < sub_env.vars.len) : (vi += 1) {
                                        const vr = sub_env.vars.items[vi];
                                        env.pushVar(vr.var_id, sub_env.aliasText(vr.alias_name))?;
                                    }
                                    let zi: usize = 0;
                                    while (zi < sub_env.zig_globals.count()) : (zi += 1) {
                                        * = env.zig_globals.pushUnique(sub_env.zig_globals.get(zi))?;
                                    }
                                    let ei: usize = 0;
                                    while (ei < sub_env.extra_error_sets.len) : (ei += 1) {
                                        env.extra_error_sets.push(sub_env.extra_error_sets.items[ei])?;
                                    }
                                }
                            }
                        }
                    }
                }
            },
            else => {},
        }
    }
}

/// BFS over imported modules collecting transitive type-level declarations (`class`/`struct`,
/// `enum`, `type`, `err`, `trait`) referenced in signatures of directly imported symbols.
pub fn collectTransitiveTypeMetadata(
    alloc: std.mem.Allocator,
    seed_modules: &StringList,
    imported_env: &ImportedEnv,
    include_paths: []const ([]const u8),
    pool: *AstPool,
    cache: *ParsedModuleCache,
    err_out: *OwnedBytes,
): RaiiColError!ManagedVec<ModularDeclRef> {
    let bg_decls = ManagedVec<ModularDeclRef>.init(alloc);
    let known_types = ManagedStringMap<u8>.init(alloc);
    const empty_src: []const u8 = "";

    let i: usize = 0;
    while (i < imported_env.decls.len) : (i += 1) {
        const dr = imported_env.decls.items[i];
        if (isTypeLevelDecl(pool, dr.decl_id)) {
            const alias = imported_env.aliasText(dr.alias_name);
            if (alias.len > 0) {
                known_types.put(alias, 1)?;
            } else if (n := declNameInPool(pool, empty_src, dr.decl_id)) {
                known_types.put(n, 1)?;
            }
        }
    }
    i = 0;
    while (i < imported_env.extra_error_sets.len) : (i += 1) {
        const es = pool.getErrorSet(imported_env.extra_error_sets.items[i]);
        known_types.put(pool.identText(empty_src, es.ident), 1)?;
    }

    let initial_needed = ManagedStringMap<u8>.init(alloc);
    i = 0;
    while (i < imported_env.decls.len) : (i += 1) {
        collectTypeRefsFromDecl(pool, empty_src, imported_env.decls.items[i].decl_id, &initial_needed)?;
    }
    i = 0;
    while (i < imported_env.vars.len) : (i += 1) {
        const v = pool.getVarDecl(imported_env.vars.items[i].var_id);
        if (v.ty != NO_NODE) collectTypeRefsFromType(pool, empty_src, v.ty, &initial_needed)?;
    }

    // Queue entries: (mod_path, needed_csv) stored in parallel StringLists
    let q_paths = StringList.init(alloc);
    let q_syms = StringList.init(alloc);
    let init_csv = OwnedBytes.init(alloc);
    let slot: usize = 0;
    while (slot < initial_needed.slotCount()) : (slot += 1) {
        if (initial_needed.isOccupied(slot)) {
            const sym = initial_needed.keyAt(slot);
            if (!known_types.contains(sym)) {
                if (init_csv.len > 0) init_csv.appendByte(',')?;
                init_csv.appendSlice(sym)?;
            }
        }
    }
    if (init_csv.len == 0) return bg_decls;

    let sm: usize = 0;
    while (sm < seed_modules.count()) : (sm += 1) {
        q_paths.push(seed_modules.get(sm))?;
        q_syms.push(init_csv.asSlice())?;
    }

    let visited_queries = ManagedStringMap<u8>.init(alloc);
    let q_head: usize = 0;
    while (q_head < q_paths.count()) : (q_head += 1) {
        const mod_abs_buf = OwnedBytes.fromSlice(alloc, q_paths.get(q_head))?;
        const mod_abs = mod_abs_buf.asSlice();
        const wanted_csv_buf = OwnedBytes.fromSlice(alloc, q_syms.get(q_head))?;
        const wanted_csv = wanted_csv_buf.asSlice();

        let missing = ManagedStringMap<u8>.init(alloc);
        let pos: usize = 0;
        while (pos < wanted_csv.len) {
            let end = pos;
            while (end < wanted_csv.len && wanted_csv[end] != ',') : (end += 1) {}
            if (end > pos) {
                const sym = wanted_csv[pos..end];
                if (!known_types.contains(sym)) missing.put(sym, 1)?;
            }
            pos = end + 1;
        }
        if (missing.count() == 0) continue;

        const idx_opt = cache.getOrParse(pool, mod_abs, err_out)?;
        if (idx_opt == null) continue;
        const mod = cache.getModule(idx_opt.?);
        const item_count = mod.body.len as usize;

        let ii: usize = 0;
        while (ii < item_count) : (ii += 1) {
            let src_opt: ([]const u8)? = null;
            let specs_opt: IdRange? = null;
            const cur_iid = pool.extra_ids.items[(mod.body.start as usize) + ii];
            switch (pool.getItem(cur_iid)) {
                .Import => |imp_id| {
                    const imp = pool.getImport(imp_id);
                    src_opt = pool.strSlice(empty_src, imp.source);
                    specs_opt = imp.specifiers;
                },
                .Export => |ex_id| {
                    const exp = pool.getExport(ex_id);
                    if (sr := exp.source) {
                        src_opt = pool.strSlice(empty_src, sr);
                        specs_opt = null;
                    }
                },
                else => {},
            }
            if (src_opt == null) continue;
            const sub_abs_opt = resolveCpEdge(alloc, mod_abs, src_opt.?, include_paths)?;
            if (sub_abs_opt == null) continue;
            let sub_abs = OwnedBytes.init(alloc);
            if (sa := sub_abs_opt) {
                sub_abs.appendSlice(sa.asSlice())?;
            }

            let sub_wanted = ManagedStringMap<u8>.init(alloc);
            let qkey = OwnedBytes.init(alloc);

            if (sp_range := specs_opt) {
                const specs = pool.getIdSlice(sp_range);
                let has_star = specs.len == 0;
                let sk: usize = 0;
                while (sk < specs.len) : (sk += 1) {
                    if (std.mem.eql(u8, pool.identText(empty_src, pool.getImportSpec(specs[sk]).imported), "*")) {
                        has_star = true;
                        break;
                    }
                }
                if (has_star) {
                    let ms: usize = 0;
                    while (ms < missing.slotCount()) : (ms += 1) {
                        if (missing.isOccupied(ms)) {
                            const sym = missing.keyAt(ms);
                            qkey.clear();
                            qkey.appendSlice(sub_abs.asSlice())?;
                            qkey.appendByte('|')?;
                            qkey.appendSlice(sym)?;
                            if (!visited_queries.contains(qkey.asSlice())) {
                                visited_queries.put(qkey.asSlice(), 1)?;
                                sub_wanted.put(sym, 1)?;
                            }
                        }
                    }
                } else {
                    sk = 0;
                    while (sk < specs.len) : (sk += 1) {
                        const sp = pool.getImportSpec(specs[sk]);
                        const loc_n = pool.identText(empty_src, sp.local);
                        const imp_n = pool.identText(empty_src, sp.imported);
                        if (missing.contains(loc_n)) {
                            qkey.clear();
                            qkey.appendSlice(sub_abs.asSlice())?;
                            qkey.appendByte('|')?;
                            qkey.appendSlice(imp_n)?;
                            if (!visited_queries.contains(qkey.asSlice())) {
                                visited_queries.put(qkey.asSlice(), 1)?;
                                sub_wanted.put(imp_n, 1)?;
                            }
                        }
                    }
                }
            } else {
                let ms: usize = 0;
                while (ms < missing.slotCount()) : (ms += 1) {
                    if (missing.isOccupied(ms)) {
                        const sym = missing.keyAt(ms);
                        qkey.clear();
                        qkey.appendSlice(sub_abs.asSlice())?;
                        qkey.appendByte('|')?;
                        qkey.appendSlice(sym)?;
                        if (!visited_queries.contains(qkey.asSlice())) {
                            visited_queries.put(qkey.asSlice(), 1)?;
                            sub_wanted.put(sym, 1)?;
                        }
                    }
                }
            }

            if (sub_wanted.count() == 0) continue;

            let sub_env = ImportedEnv.init(alloc);
            let sub_vis = ManagedStringMap<u8>.init(alloc);
            collectExportedEnvFromModule(
                alloc, sub_abs.asSlice(), &sub_wanted, include_paths,
                pool, cache, &sub_vis, &sub_env, err_out,
            )?;

            let next_needed = ManagedStringMap<u8>.init(alloc);
            let di: usize = 0;
            while (di < sub_env.decls.len) : (di += 1) {
                const dr = sub_env.decls.items[di];
                if (!isTypeLevelDecl(pool, dr.decl_id)) continue;
                const orig_opt = declNameInPool(pool, empty_src, dr.decl_id);
                if (orig_opt == null) continue;
                const orig_name = orig_opt.?;
                if (!known_types.contains(orig_name)) {
                    known_types.put(orig_name, 1)?;
                    collectTypeRefsFromDecl(pool, empty_src, dr.decl_id, &next_needed)?;
                    bg_decls.push(ModularDeclRef{ decl_id: dr.decl_id, alias_name: StrSlice{} })?;
                }
            }

            let next_csv = OwnedBytes.init(alloc);
            let ns: usize = 0;
            while (ns < next_needed.slotCount()) : (ns += 1) {
                if (next_needed.isOccupied(ns)) {
                    const sym = next_needed.keyAt(ns);
                    if (!known_types.contains(sym)) {
                        if (next_csv.len > 0) next_csv.appendByte(',')?;
                        next_csv.appendSlice(sym)?;
                    }
                }
            }
            if (next_csv.len > 0) {
                q_paths.push(sub_abs.asSlice())?;
                q_syms.push(next_csv.asSlice())?;
            }
        }
    }

    return bg_decls;
}

// ============================================================================
// Inject Cross-File Metadata into `Codegen` & `Analyzer`
// ============================================================================

fn registerClassMetaOnCodegen(cg: *Codegen, name: []const u8, cid: ClassId, overwrite: bool): RaiiColError!void {
    if (!overwrite && cg.class_defs.contains(name)) return;
    const cls = cg.pool.getClass(cid);
    if (overwrite) cg.modular_imported_symbols.put(name, 1)?;

    let is_ref = cls.is_ref;
    let is_value = cls.is_union || cls.is_static;
    const metas = cg.pool.getIdSlice(cls.meta);
    let mi: usize = 0;
    while (mi < metas.len) : (mi += 1) {
        const mn = cg.astIdentText(cg.pool.getMetaItem(metas[mi]).name);
        if (std.mem.eql(u8, mn, "ref")) is_ref = true;
        if (std.mem.eql(u8, mn, "value") || std.mem.eql(u8, mn, "struct")
            || std.mem.eql(u8, mn, "c") || std.mem.eql(u8, mn, "extern")
            || std.mem.eql(u8, mn, "fix") || std.mem.eql(u8, mn, "opaque")
            || std.mem.eql(u8, mn, "packed"))
        {
            is_value = true;
        }
    }
    if (is_ref && !is_value) cg.ref_classes.put(name, 1)?;
    if (is_value) cg.value_classes.put(name, 1)?;

    const mids = cg.pool.getIdSlice(cls.methods);
    let k: usize = 0;
    while (k < mids.len) : (k += 1) {
        const m = cg.pool.getFunc(mids[k]);
        if (!m.is_static && std.mem.eql(u8, cg.astIdentText(m.ident), "__cp_deinit")) {
            cg.raii_types.put(name, 1)?;
        }
    }
    cg.class_defs.put(name, cid)?;
}

pub fn populateCodegenFromEnv(cg: *Codegen, env: &ImportedEnv): RaiiColError!void {
    let i: usize = 0;
    while (i < env.decls.len) : (i += 1) {
        const dr = env.decls.items[i];
        const alias = env.aliasText(dr.alias_name);
        switch (cg.pool.getDecl(dr.decl_id)) {
            .Func => |fid| {
                const name = if (alias.len > 0) alias else cg.astIdentText(cg.pool.getFunc(fid).ident);
                cg.modular_imported_symbols.put(name, 1)?;
                // Mirror Rust `cpc/src/modular.rs:848`: imported functions populate `fn_sigs`
                // only (NOT `fn_sigs_all`), so local declarations with the same name in the
                // current module always shadow imported functions cleanly.
                cg.fn_sigs.put(name, fid)?;
            },
            .Class => |cid| {
                const name = if (alias.len > 0) alias else cg.astIdentText(cg.pool.getClass(cid).ident);
                registerClassMetaOnCodegen(cg, name, cid, true)?;
            },
            .Enum => |eid| {
                const name = if (alias.len > 0) alias else cg.astIdentText(cg.pool.getEnum(eid).ident);
                cg.modular_imported_symbols.put(name, 1)?;
                cg.enum_defs.put(name, eid)?;
            },
            .ErrorSet => |esid| {
                const es = cg.pool.getErrorSet(esid);
                const name = if (alias.len > 0) alias else cg.astIdentText(es.ident);
                cg.modular_imported_symbols.put(name, 1)?;
                cg.error_sets.put(name, esid)?;
                if (!es.unions.isEmpty() || es.variants.isEmpty()) {
                    cg.open_error_sets.put(name, 1)?;
                }
            },
            .Trait => |tid| {
                const name = if (alias.len > 0) alias else cg.astIdentText(cg.pool.getTrait(tid).ident);
                cg.modular_imported_symbols.put(name, 1)?;
                cg.trait_defs.put(name, tid)?;
            },
            .TypeAlias => |taid| {
                const name = if (alias.len > 0) alias else cg.astIdentText(cg.pool.getTypeAlias(taid).ident);
                cg.modular_imported_symbols.put(name, 1)?;
                cg.type_aliases.put(name, taid)?;
            },
            .Dec => |did| {
                const name = if (alias.len > 0) alias else cg.astIdentText(cg.pool.getDecDef(did).ident);
                cg.dec_defs.put(name, did)?;
            },
            else => {},
        }
    }

    i = 0;
    while (i < env.vars.len) : (i += 1) {
        const vr = env.vars.items[i];
        const v = cg.pool.getVarDecl(vr.var_id);
        if (v.pat == NO_NODE) continue;
        switch (cg.pool.getPattern(v.pat)) {
            .Ident => |id| {
                const alias = env.aliasText(vr.alias_name);
                const vname = if (alias.len > 0) alias else cg.astIdentText(id);
                cg.modular_imported_symbols.put(vname, 1)?;
                if (v.ty != NO_NODE) {
                    cg.var_types.put(vname, v.ty)?;
                    cg.global_var_types.put(vname, v.ty)?;
                }
                if (v.kind == VarDeclKind.Const && v.init_expr != NO_NODE) {
                    cg.recordStdOrTestingAlias(vname, v.init_expr)?;
                    cg.recordConstZigErrorSet(vname, id.span, v.init_expr)?;
                }
                if (!v.is_extern && v.kind == VarDeclKind.Const && vname.len > 0 && vname[0] >= 'A' && vname[0] <= 'Z') {
                    cg.value_classes.put(vname, 1)?;
                }
            },
            else => {},
        }
    }

    i = 0;
    while (i < env.zig_globals.count()) : (i += 1) {
        const zg = env.zig_globals.get(i);
        cg.value_classes.put(zg, 1)?;
    }

    i = 0;
    while (i < env.extra_error_sets.len) : (i += 1) {
        const esid = env.extra_error_sets.items[i];
        const es = cg.pool.getErrorSet(esid);
        const ename = cg.astIdentText(es.ident);
        if (!cg.error_sets.contains(ename)) {
            cg.error_sets.put(ename, esid)?;
        }
        if (!es.unions.isEmpty() || es.variants.isEmpty()) {
            cg.open_error_sets.put(ename, 1)?;
        }
    }
}

pub fn populateCodegenBackgroundTypes(
    cg: *Codegen,
    bg_decls: []const ModularDeclRef,
): RaiiColError!void {
    let i: usize = 0;
    while (i < bg_decls.len) : (i += 1) {
        const dr = bg_decls[i];
        switch (cg.pool.getDecl(dr.decl_id)) {
            .Class => |cid| {
                const name = cg.astIdentText(cg.pool.getClass(cid).ident);
                registerClassMetaOnCodegen(cg, name, cid, false)?;
            },
            .Enum => |eid| {
                const name = cg.astIdentText(cg.pool.getEnum(eid).ident);
                if (!cg.enum_defs.contains(name)) cg.enum_defs.put(name, eid)?;
            },
            .TypeAlias => |taid| {
                const name = cg.astIdentText(cg.pool.getTypeAlias(taid).ident);
                if (!cg.type_aliases.contains(name)) cg.type_aliases.put(name, taid)?;
            },
            .ErrorSet => |esid| {
                const es = cg.pool.getErrorSet(esid);
                const name = cg.astIdentText(es.ident);
                if (!cg.error_sets.contains(name)) cg.error_sets.put(name, esid)?;
                if (!es.unions.isEmpty() || es.variants.isEmpty()) cg.open_error_sets.put(name, 1)?;
            },
            .Trait => |tid| {
                const name = cg.astIdentText(cg.pool.getTrait(tid).ident);
                if (!cg.trait_defs.contains(name)) cg.trait_defs.put(name, tid)?;
            },
            else => {},
        }
    }
}

pub fn populateAnalyzerFromEnv(az: *Analyzer, env: &ImportedEnv): RaiiColError!void {
    let i: usize = 0;
    while (i < env.decls.len) : (i += 1) {
        az.registerImportedDecl(env.decls.items[i].decl_id)?;
    }
    i = 0;
    while (i < env.vars.len) : (i += 1) {
        az.registerImportedVar(az.pool.getVarDecl(env.vars.items[i].var_id))?;
    }
}

pub fn populateAnalyzerBackgroundTypes(
    az: *Analyzer,
    bg_decls: []const ModularDeclRef,
): RaiiColError!void {
    let i: usize = 0;
    while (i < bg_decls.len) : (i += 1) {
        const did = bg_decls[i].decl_id;
        switch (az.pool.getDecl(did)) {
            .Class, .Enum, .TypeAlias, .ErrorSet, .Trait => {
                az.registerImportedDecl(did)?;
            },
            else => {},
        }
    }
}

/// Loads cross-file imported declaration metadata (`type_aliases`, `enum_defs`, `class_defs`,
/// `fn_sigs`, `error_sets`, `imported_ns_fn_sigs`, plus transitive type definitions) for
/// single-file `--lib` compilation without merging imported items into the emitted Zig module.
pub fn populateLibModeImportedMetadata(
    alloc: std.mem.Allocator,
    input_path: []const u8,
    pool: *AstPool,
    source: []const u8,
    module: Module,
    include_paths: []const ([]const u8),
    cg: *Codegen,
): RaiiColError!void {
    const input_abs = canonicalizePath(alloc, input_path)?;
    let cache = ParsedModuleCache.init(alloc);
    let imported_env = ImportedEnv.init(alloc);
    let env_visited = ManagedStringMap<u8>.init(alloc);
    let seed_modules = StringList.init(alloc);
    let ns_names = StringList.init(alloc);
    let ns_paths = StringList.init(alloc);
    let err_out = OwnedBytes.init(alloc);

    const item_count = module.body.len as usize;
    let i: usize = 0;
    while (i < item_count) : (i += 1) {
        const cur_iid = pool.extra_ids.items[(module.body.start as usize) + i];
        switch (pool.getItem(cur_iid)) {
            .Import => |imp_id| {
                const imp = pool.getImport(imp_id);
                const src_buf = OwnedBytes.fromSlice(alloc, pool.strSlice(source, imp.source))?;
                const target_opt = resolveCpEdge(alloc, input_abs.asSlice(), src_buf.asSlice(), include_paths)?;
                if (target_abs := target_opt) {
                    * = seed_modules.pushUnique(target_abs.asSlice())?;
                    if (def := imp.default_specifier) {
                        ns_names.push(pool.identText(source, def))?;
                        ns_paths.push(target_abs.asSlice())?;
                    }
                    // Build `wanted_names` for explicit named imports (`import { a, b } from ...`)
                    // so unrelated symbols in the target module cannot shadow other imports.
                    let has_star = false;
                    let has_named = false;
                    let wanted = ManagedStringMap<u8>.init(alloc);
                    const spec_count = imp.specifiers.len as usize;
                    let si0: usize = 0;
                    while (si0 < spec_count) : (si0 += 1) {
                        const sp = pool.getImportSpec(pool.extra_ids.items[(imp.specifiers.start as usize) + si0]);
                        const orig_n = pool.identText(source, sp.imported);
                        if (std.mem.eql(u8, orig_n, "*")) {
                            has_star = true;
                        } else {
                            has_named = true;
                            wanted.put(orig_n, 1)?;
                        }
                    }
                    const want_ptr: (&ManagedStringMap<u8>)? = if (has_named && !has_star) &wanted else null;
                    collectExportedEnvFromModule(
                        alloc, target_abs.asSlice(), want_ptr, include_paths,
                        pool, &cache, &env_visited, &imported_env, &err_out,
                    )?;
                    // Explicit named aliases (`orig as local`)
                    let si: usize = 0;
                    while (si < spec_count) : (si += 1) {
                        const sp = pool.getImportSpec(pool.extra_ids.items[(imp.specifiers.start as usize) + si]);
                        const orig_buf = OwnedBytes.fromSlice(alloc, pool.identText(source, sp.imported))?;
                        const loc_buf = OwnedBytes.fromSlice(alloc, pool.identText(source, sp.local))?;
                        const orig_n = orig_buf.asSlice();
                        const loc_n = loc_buf.asSlice();
                        if (!std.mem.eql(u8, orig_n, "*") && !std.mem.eql(u8, orig_n, loc_n)) {
                            let sub_w = ManagedStringMap<u8>.init(alloc);
                            sub_w.put(orig_n, 1)?;
                            let sub_env = ImportedEnv.init(alloc);
                            let sub_vis = ManagedStringMap<u8>.init(alloc);
                            collectExportedEnvFromModule(
                                alloc, target_abs.asSlice(), &sub_w, include_paths,
                                pool, &cache, &sub_vis, &sub_env, &err_out,
                            )?;
                            let di: usize = 0;
                            while (di < sub_env.decls.len) : (di += 1) {
                                imported_env.pushDecl(sub_env.decls.items[di].decl_id, loc_n)?;
                            }
                        }
                    }
                }
            },
            else => {},
        }
    }

    const bg_types = collectTransitiveTypeMetadata(
        alloc, &seed_modules, &imported_env, include_paths, pool, &cache, &err_out,
    )?;
    populateCodegenFromEnv(cg, &imported_env)?;
    populateCodegenBackgroundTypes(cg, bg_types.asSlice())?;

    let ni: usize = 0;
    while (ni < ns_names.count()) : (ni += 1) {
        let ns_env = ImportedEnv.init(alloc);
        let ns_vis = ManagedStringMap<u8>.init(alloc);
        collectExportedEnvFromModule(
            alloc, ns_paths.get(ni), null, include_paths,
            pool, &cache, &ns_vis, &ns_env, &err_out,
        )?;
        let di: usize = 0;
        while (di < ns_env.decls.len) : (di += 1) {
            switch (pool.getDecl(ns_env.decls.items[di].decl_id)) {
                .Func => |fid| {
                    cg.registerImportedNsFnSig(ns_names.get(ni), cg.astIdentText(pool.getFunc(fid).ident), fid)?;
                },
                else => {},
            }
        }
    }
}
