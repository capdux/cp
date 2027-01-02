// cpc_cp/src/sema/coerce_ext.cp
// Generic type substitution, pattern binding analysis, and inner function hoisting
// split out from `sema/coerce.cp` to keep every module <= 1,400 LOC.
// Source parity: `cpc/src/sema/coerce.rs` (pattern/hoist helpers + generic substitution).

import std from "std";
import { ManagedVec, ManagedStringMap, RaiiColError } from "cap:col";
import { Span, NO_NODE } from "../span.cp";
import { IdRange, PatternId, StmtId, VarDeclKind } from "../ast.cp";
import {
    SemaTypeId, SemaIdRange, SemaField, SemaType,
    SemaFixedArray, SemaResultType, SemaBorrowType, SemaGenericInstance,
    SemaSentinelType, SemaAlignedType,
    TY_ANY,
} from "./types.cp";
import { Analyzer, SymbolKind, VarState, OwnershipState, isReservedWord } from "./state.cp";
import {
    emitReservedIdent, emitDuplicateVarDecl, emitMultipleRestInPattern,
    emitTypeMismatch, emitUndefinedSymbol,
} from "./diag.cp";

// ============================================================================
// Generic Type Substitution
// ============================================================================

/// Substitute generic type parameters (`param_names[i] -> arg_types[i]`) recursively
/// through compound `SemaTypeId`s without modifying existing pool nodes.
pub fn substituteGenericType(
    az: *Analyzer,
    ty: SemaTypeId,
    param_names: []const ([]const u8),
    arg_types: []const SemaTypeId,
): RaiiColError!SemaTypeId {
    return substDepth(az, ty, param_names, arg_types, 0);
}

fn lookupSubstParam(name: []const u8, param_names: []const ([]const u8), arg_types: []const SemaTypeId): SemaTypeId? {
    const n = if (param_names.len < arg_types.len) param_names.len else arg_types.len;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        if (std.mem.eql(u8, param_names[i], name)) return arg_types[i];
    }
    return null;
}

fn substDepth(
    az: *Analyzer,
    ty: SemaTypeId,
    param_names: []const ([]const u8),
    arg_types: []const SemaTypeId,
    depth: u32,
): RaiiColError!SemaTypeId {
    if (depth > 24 || param_names.len == 0) return ty;
    switch (az.ty_pool.get(ty)) {
        .TypeParam => |s| {
            if (rep := lookupSubstParam(az.ty_pool.strSlice(s), param_names, arg_types)) return rep;
            return ty;
        },
        .Ref => |s| {
            if (rep := lookupSubstParam(az.ty_pool.strSlice(s), param_names, arg_types)) return rep;
            return ty;
        },
        .Slice => |inner| {
            const ni = substDepth(az, inner, param_names, arg_types, depth + 1)?;
            return if (ni == inner) ty else az.ty_pool.mkSlice(ni)?;
        },
        .FixedArray => |fa| {
            const ne = substDepth(az, fa.elem, param_names, arg_types, depth + 1)?;
            if (ne == fa.elem) return ty;
            return az.ty_pool.pushNode(SemaType{
                FixedArray: SemaFixedArray{
                    elem: ne, size_kind: fa.size_kind, size_lit: fa.size_lit, size_text: fa.size_text,
                },
            });
        },
        .Optional => |inner| {
            const ni = substDepth(az, inner, param_names, arg_types, depth + 1)?;
            return if (ni == inner) ty else az.ty_pool.mkOptional(ni)?;
        },
        .ErrorUnion => |inner| {
            const ni = substDepth(az, inner, param_names, arg_types, depth + 1)?;
            return if (ni == inner) ty else az.ty_pool.mkErrorUnion(ni)?;
        },
        .ResultType => |rt| {
            const nok = substDepth(az, rt.ok_ty, param_names, arg_types, depth + 1)?;
            if (nok == rt.ok_ty) return ty;
            return az.ty_pool.pushNode(SemaType{
                ResultType: SemaResultType{
                    ok_ty: nok, err_kind: rt.err_kind, err_name: rt.err_name, err_names: rt.err_names,
                },
            });
        },
        .BorrowType => |bt| {
            const ni = substDepth(az, bt.inner, param_names, arg_types, depth + 1)?;
            if (ni == bt.inner) return ty;
            return az.ty_pool.pushNode(SemaType{
                BorrowType: SemaBorrowType{ inner: ni, is_mut: bt.is_mut, lifetimes: bt.lifetimes },
            });
        },
        .Shared => |inner| {
            const ni = substDepth(az, inner, param_names, arg_types, depth + 1)?;
            return if (ni == inner) ty else az.ty_pool.mkShared(ni)?;
        },
        .RawPtr => |rp| {
            const ni = substDepth(az, rp.inner, param_names, arg_types, depth + 1)?;
            return if (ni == rp.inner) ty else az.ty_pool.mkRawPtr(ni, rp.depth)?;
        },
        .ManyRawPtr => |inner| {
            const ni = substDepth(az, inner, param_names, arg_types, depth + 1)?;
            return if (ni == inner) ty else az.ty_pool.mkManyRawPtr(ni)?;
        },
        .CPtr => |inner| {
            const ni = substDepth(az, inner, param_names, arg_types, depth + 1)?;
            return if (ni == inner) ty else az.ty_pool.mkCPtr(ni)?;
        },
        .SentinelPtr => |sp| {
            const ni = substDepth(az, sp.inner, param_names, arg_types, depth + 1)?;
            if (ni == sp.inner) return ty;
            return az.ty_pool.pushNode(SemaType{
                SentinelPtr: SemaSentinelType{ inner: ni, sentinel: sp.sentinel },
            });
        },
        .SentinelSlice => |ss| {
            const ni = substDepth(az, ss.inner, param_names, arg_types, depth + 1)?;
            if (ni == ss.inner) return ty;
            return az.ty_pool.pushNode(SemaType{
                SentinelSlice: SemaSentinelType{ inner: ni, sentinel: ss.sentinel },
            });
        },
        .Aligned => |al| {
            const ni = substDepth(az, al.inner, param_names, arg_types, depth + 1)?;
            if (ni == al.inner) return ty;
            return az.ty_pool.pushNode(SemaType{
                Aligned: SemaAlignedType{ qual: al.qual, inner: ni },
            });
        },
        .Map => |pair| {
            const nk = substDepth(az, pair.key, param_names, arg_types, depth + 1)?;
            const nv = substDepth(az, pair.val, param_names, arg_types, depth + 1)?;
            return if (nk == pair.key && nv == pair.val) ty else az.ty_pool.mkMap(nk, nv)?;
        },
        .Dict => |pair| {
            const nk = substDepth(az, pair.key, param_names, arg_types, depth + 1)?;
            const nv = substDepth(az, pair.val, param_names, arg_types, depth + 1)?;
            return if (nk == pair.key && nv == pair.val) ty else az.ty_pool.mkDict(nk, nv)?;
        },
        .Set => |inner| {
            const ni = substDepth(az, inner, param_names, arg_types, depth + 1)?;
            return if (ni == inner) ty else az.ty_pool.mkSet(ni)?;
        },
        .Tuple => |tr| {
            let out = ManagedVec<SemaTypeId>.init(az.alloc);
            let changed = false;
            let i: usize = 0;
            while (i < (tr.len as usize)) : (i += 1) {
                const orig = az.ty_pool.extra_types.items[(tr.start as usize) + i];
                const ne = substDepth(az, orig, param_names, arg_types, depth + 1)?;
                if (ne != orig) changed = true;
                out.push(ne)?;
            }
            return if (!changed) ty else az.ty_pool.mkTuple(out.asSlice())?;
        },
        .GenericInstance => |gi| {
            let out = ManagedVec<SemaTypeId>.init(az.alloc);
            let changed = false;
            let i: usize = 0;
            while (i < (gi.type_args.len as usize)) : (i += 1) {
                const orig = az.ty_pool.extra_types.items[(gi.type_args.start as usize) + i];
                const na = substDepth(az, orig, param_names, arg_types, depth + 1)?;
                if (na != orig) changed = true;
                out.push(na)?;
            }
            if (!changed) return ty;
            const range = az.ty_pool.pushTypeList(out.asSlice())?;
            return az.ty_pool.pushNode(SemaType{
                GenericInstance: SemaGenericInstance{ name: gi.name, type_args: range },
            });
        },
        .Fn => |ft| {
            let out = ManagedVec<SemaTypeId>.init(az.alloc);
            let changed = false;
            let i: usize = 0;
            while (i < (ft.params.len as usize)) : (i += 1) {
                const orig = az.ty_pool.extra_types.items[(ft.params.start as usize) + i];
                const np = substDepth(az, orig, param_names, arg_types, depth + 1)?;
                if (np != orig) changed = true;
                out.push(np)?;
            }
            const nr = substDepth(az, ft.ret, param_names, arg_types, depth + 1)?;
            if (nr != ft.ret) changed = true;
            return if (!changed) ty else az.ty_pool.mkFn(out.asSlice(), nr, ft.is_c, ft.is_async)?;
        },
        else => return ty,
    }
}

// ============================================================================
// Pattern Binding & Inner Function Hoisting (1:1 with bottom of `coerce.rs`)
// ============================================================================

pub fn analyzePattern(az: *Analyzer, pat_id: PatternId, ty: SemaTypeId, kind: VarDeclKind): RaiiColError!bool {
    if (pat_id == NO_NODE) return true;
    switch (az.pool.getPattern(pat_id)) {
        .Ident => |ident| {
            const name = az.pool.identText(az.source, ident);
            if (!std.mem.startsWith(u8, name, "@\"") && isReservedWord(name)) {
                emitReservedIdent(az, name, ident.span, false)?;
            }
            if (az.currentScopeDepth() > 0 && az.isDefinedInCurrentScope(name)) {
                emitDuplicateVarDecl(az, name, ident.span)?;
                return false;
            }
            az.define(name, SymbolKind{
                Var: VarState{
                    ty: ty,
                    kind: kind,
                    ownership: OwnershipState.Owned,
                    is_mut: kind == VarDeclKind.Let,
                    decl_span: ident.span,
                },
            }, ident.span)?;
            return true;
        },
        .Rest => |inner| return analyzePattern(az, inner, ty, kind),
        .Tuple => |range| {
            const base_ty = az.ty_pool.stripBorrow(ty);
            const elems = az.pool.getIdSlice(range);
            let rest_count: usize = 0;
            let rest_idx: usize = 0;
            let i: usize = 0;
            while (i < elems.len) : (i += 1) {
                if (az.pool.getPattern(elems[i]) == .Rest) {
                    rest_count += 1;
                    rest_idx = i;
                }
            }
            if (rest_count > 1) {
                emitMultipleRestInPattern(az, Span.empty())?;
                return false;
            }
            let elem_tys = ManagedVec<SemaTypeId>.init(az.alloc);
            let is_slice_like = false;
            let slice_inner: SemaTypeId = TY_ANY;
            switch (az.ty_pool.get(base_ty)) {
                .Tuple => |tr| { elem_tys.appendSlice(az.ty_pool.getTypeList(tr))?; },
                .Object => |orng| {
                    const flds = az.ty_pool.getFieldList(orng);
                    let k: usize = 0;
                    while (k < flds.len) : (k += 1) { elem_tys.push(flds[k].ty)?; }
                },
                .Slice => |inner| { is_slice_like = true; slice_inner = inner; },
                .Any, .Unknown => { is_slice_like = true; slice_inner = TY_ANY; },
                else => {
                    const empty_tup = az.ty_pool.mkTuple(&.{})?;
                    emitTypeMismatch(az, empty_tup, base_ty, Span.empty())?;
                    return false;
                },
            }
            if (is_slice_like) {
                const rest_slice = az.ty_pool.mkSlice(slice_inner)?;
                let k: usize = 0;
                while (k < elems.len) : (k += 1) {
                    const ety = if (rest_count == 1 && k == rest_idx) rest_slice else slice_inner;
                    if (!analyzePattern(az, elems[k], ety, kind)?) return false;
                }
                return true;
            }
            if (rest_count == 1) {
                const prefix_len = rest_idx;
                const suffix_len = elems.len - 1 - rest_idx;
                if (elem_tys.len < prefix_len + suffix_len) {
                    const empty_tup = az.ty_pool.mkTuple(&.{})?;
                    emitTypeMismatch(az, empty_tup, base_ty, Span.empty())?;
                    return false;
                }
                let k: usize = 0;
                while (k < prefix_len) : (k += 1) {
                    if (!analyzePattern(az, elems[k], elem_tys.items[k], kind)?) return false;
                }
                const rest_elem = if (rest_idx < elem_tys.len) elem_tys.items[rest_idx]
                    else if (elem_tys.len > 0) elem_tys.items[0] else TY_ANY;
                const rest_slice = az.ty_pool.mkSlice(rest_elem)?;
                if (!analyzePattern(az, elems[rest_idx], rest_slice, kind)?) return false;
                let s: usize = rest_idx + 1;
                while (s < elems.len) : (s += 1) {
                    const off = elems.len - s;
                    if (!analyzePattern(az, elems[s], elem_tys.items[elem_tys.len - off], kind)?) return false;
                }
                return true;
            }
            if (elems.len > elem_tys.len) {
                const empty_tup = az.ty_pool.mkTuple(&.{})?;
                emitTypeMismatch(az, empty_tup, base_ty, Span.empty())?;
                return false;
            }
            let k: usize = 0;
            while (k < elems.len) : (k += 1) {
                if (!analyzePattern(az, elems[k], elem_tys.items[k], kind)?) return false;
            }
            return true;
        },
        .Object => |range| {
            const props = az.pool.getIdSlice(range);
            let rest_count: usize = 0;
            let i: usize = 0;
            while (i < props.len) : (i += 1) {
                if (az.pool.getObjectPatProp(props[i]).is_rest) rest_count += 1;
            }
            if (rest_count > 1) {
                emitMultipleRestInPattern(az, Span.empty())?;
                return false;
            }
            const base_ty = az.ty_pool.stripBorrow(ty);
            let flds_range = SemaIdRange.empty();
            let valid_target = true;
            switch (az.ty_pool.get(base_ty)) {
                .Object => |orng| { flds_range = orng; },
                .Ref => |rs| {
                    if (cidx := az.classes.get(az.ty_pool.strSlice(rs))) {
                        flds_range = az.class_infos.items[cidx as usize].fields;
                    }
                },
                .Any, .Unknown => {},
                else => { valid_target = false; },
            }
            if (!valid_target) {
                const pat_span = if (props.len > 0) az.pool.getObjectPatProp(props[0]).key.span else Span.empty();
                const empty_obj = az.ty_pool.mkObject(&.{})?;
                emitTypeMismatch(az, empty_obj, base_ty, pat_span)?;
                return false;
            }
            let non_rest = ManagedStringMap<u8>.init(az.alloc);
            let pi: usize = 0;
            while (pi < props.len) : (pi += 1) {
                const p = az.pool.getObjectPatProp(props[pi]);
                if (!p.is_rest) non_rest.put(az.pool.identText(az.source, p.key), 1)?;
            }
            let k: usize = 0;
            while (k < props.len) : (k += 1) {
                const p = az.pool.getObjectPatProp(props[k]);
                const kname = az.pool.identText(az.source, p.key);
                if (p.is_rest) {
                    if (std.mem.eql(u8, kname, "*")) continue;
                    if (p.val != NO_NODE && az.pool.getPattern(p.val) == .Wildcard) continue;
                    let rem = ManagedVec<SemaField>.init(az.alloc);
                    let fi: usize = 0;
                    while (fi < (flds_range.len as usize)) : (fi += 1) {
                        const fld = az.ty_pool.fields.items[(flds_range.start as usize) + fi];
                        if (!non_rest.contains(az.ty_pool.strSlice(fld.name))) rem.push(fld)?;
                    }
                    const rest_ty = az.ty_pool.mkObject(rem.asSlice())?;
                    if (p.val != NO_NODE) {
                        if (!analyzePattern(az, p.val, rest_ty, kind)?) return false;
                    } else {
                        az.define(kname, SymbolKind{
                            Var: VarState{ ty: rest_ty, kind: kind, is_mut: kind == VarDeclKind.Let, decl_span: p.key.span },
                        }, p.key.span)?;
                    }
                    continue;
                }
                let fty: SemaTypeId = TY_ANY;
                if (flds_range.len > 0) {
                    let found_fld = false;
                    let fi: usize = 0;
                    while (fi < (flds_range.len as usize)) : (fi += 1) {
                        const fld = az.ty_pool.fields.items[(flds_range.start as usize) + fi];
                        if (std.mem.eql(u8, az.ty_pool.strSlice(fld.name), kname)) {
                            fty = fld.ty;
                            found_fld = true;
                            break;
                        }
                    }
                    if (!found_fld) {
                        emitUndefinedSymbol(az, kname, p.key.span)?;
                        return false;
                    }
                }
                if (p.val != NO_NODE) {
                    if (!analyzePattern(az, p.val, fty, kind)?) return false;
                } else {
                    az.define(kname, SymbolKind{
                        Var: VarState{ ty: fty, kind: kind, is_mut: kind == VarDeclKind.Let, decl_span: p.key.span },
                    }, p.key.span)?;
                }
            }
            return true;
        },
        .Binding => |bp| {
            const name = az.pool.identText(az.source, bp.ident);
            if (az.isDefinedInCurrentScope(name)) {
                emitDuplicateVarDecl(az, name, bp.ident.span)?;
                return false;
            }
            az.define(name, SymbolKind{
                Var: VarState{ ty: ty, kind: kind, is_mut: kind == VarDeclKind.Let, decl_span: bp.ident.span },
            }, bp.ident.span)?;
            return analyzePattern(az, bp.subpat, ty, kind);
        },
        .TypeMatch => |tm| {
            const name = az.pool.identText(az.source, tm.ident);
            if (az.isDefinedInCurrentScope(name)) {
                emitDuplicateVarDecl(az, name, tm.ident.span)?;
                return false;
            }
            const pty = az.astTypeToSemaType(tm.ty)?;
            az.define(name, SymbolKind{
                Var: VarState{ ty: pty, kind: kind, is_mut: kind == VarDeclKind.Let, decl_span: tm.ident.span },
            }, tm.ident.span)?;
            return true;
        },
        else => return true,
    }
}

pub fn hoistInnerFuncs(az: *Analyzer, stmts_range: IdRange): RaiiColError!void {
    const stmts = az.pool.getIdSlice(stmts_range);
    let i: usize = 0;
    while (i < stmts.len) : (i += 1) {
        switch (az.pool.getStmt(stmts[i] as StmtId)) {
            .Func => |fn_id| { * = az.registerFuncFromAst(fn_id)?; },
            else => {},
        }
    }
}
