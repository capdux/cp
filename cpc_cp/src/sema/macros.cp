// cpc_cp/src/sema/macros.cp
// 1:1 lossless port of `cpc/src/sema/macros.rs` + meta/attribute registration &
// validation from `cpc/src/sema/decl.rs`:
// `@meta`/`@dec`/`@macro` registration, built-in & user attribute validation,
// `isConstExpr`, anti-cycle & hygiene guardrails, class/enum derive macro expansion
// (`@Json`, `@Table`, `@ToString`, `@Debug`, `@Copy`, `@Clone`, `@PartialEq`, `@Eq`,
// `@Comparable`, `@Hash`, `@Default`, custom `macro` blocks with AST substitution),
// and memberwise `init` auto-generation.

import std from "std";
import { OwnedBytes, ManagedVec, ManagedStringMap, RaiiColError } from "cap:col";
import { Span, NO_NODE } from "../span.cp";
import {
    StrRef, IdRange, Ident, Module, Decl,
    FuncId, ClassId, EnumDeclId, DecDefId, MacroDefId,
    MetaDef, MetaItem, MetaArg, Function, Class, EnumDecl,
    Param, Field, BlockStmt, ReturnStmt, VarDecl, VarDeclKind,
    IfStmt, WhileStmt, ForStmt, Stmt, StmtId, Pattern, PatternId,
    TypeNode, TypeId, BinaryOp, BinExpr, CallExpr, MemberExpr,
    BuiltinCall, BorrowTypeNode, Lit, Expr, ExprId,
} from "../ast.cp";
import { AstPool } from "../ast_pool.cp";
import { SemaStr, SemaTypeId, NO_SEMA_TYPE, TY_VOID } from "./types.cp";
import {
    Analyzer, MetaDefInfo, MacroCallEntry, FuncSig, SymbolKind,
} from "./state.cp";
import { emitMetaError } from "./diag.cp";

// ============================================================================
// Built-in Compiler Attributes & Const-Expression Classification
// ============================================================================

pub fn isBuiltinAttribute(name: []const u8): bool {
    return std.mem.eql(u8, name, "c")
        || std.mem.eql(u8, name, "packed")
        || std.mem.eql(u8, name, "extern")
        || std.mem.eql(u8, name, "value")
        || std.mem.eql(u8, name, "root")
        || std.mem.eql(u8, name, "arena")
        || std.mem.eql(u8, name, "workers")
        || std.mem.eql(u8, name, "comptime")
        || std.mem.eql(u8, name, "inline")
        || std.mem.eql(u8, name, "export")
        || std.mem.eql(u8, name, "noinline")
        || std.mem.eql(u8, name, "cold")
        || std.mem.eql(u8, name, "hot")
        || std.mem.eql(u8, name, "align")
        || std.mem.eql(u8, name, "pre")
        || std.mem.eql(u8, name, "ret")
        || std.mem.eql(u8, name, "json")
        || std.mem.eql(u8, name, "json_ignore")
        || std.mem.eql(u8, name, "cfg")
        || std.mem.eql(u8, name, "reflect")
        || std.mem.eql(u8, name, "target")
        || std.mem.eql(u8, name, "once")
        || std.mem.eql(u8, name, "meta")
        || std.mem.eql(u8, name, "deprecated")
        || std.mem.eql(u8, name, "allow")
        || std.mem.eql(u8, name, "deny")
        || std.mem.eql(u8, name, "test")
        || std.mem.eql(u8, name, "bench")
        || std.mem.eql(u8, name, "fuzz")
        || std.mem.eql(u8, name, "simd")
        || std.mem.eql(u8, name, "pure")
        || std.mem.eql(u8, name, "threadlocal")
        || std.mem.eql(u8, name, "linksection")
        || std.mem.eql(u8, name, "callconv")
        || std.mem.eql(u8, name, "weak");
}

pub fn isConstExpr(pool: *AstPool, expr_id: ExprId): bool {
    if (expr_id == NO_NODE) return false;
    switch (pool.getExpr(expr_id)) {
        .Lit, .Ident => return true,
        .EnumInit => |ei_id| {
            const ei = pool.getEnumInit(ei_id);
            if (fs := ei.fields) {
                const fids = pool.getIdSlice(fs);
                let i: usize = 0;
                while (i < fids.len) : (i += 1) {
                    if (!isConstExpr(pool, pool.getEnumInitField(fids[i]).val)) return false;
                }
            }
            if (ts := ei.tuple_args) {
                const tids = pool.getIdSlice(ts);
                let i: usize = 0;
                while (i < tids.len) : (i += 1) {
                    if (!isConstExpr(pool, tids[i])) return false;
                }
            }
            return true;
        },
        .Member => |mem_id| return isConstExpr(pool, pool.getMemberExpr(mem_id).obj),
        .Array => |range| {
            const els = pool.getIdSlice(range);
            let i: usize = 0;
            while (i < els.len) : (i += 1) {
                if (!isConstExpr(pool, els[i])) return false;
            }
            return true;
        },
        .ArrayRepeat => |rep| return isConstExpr(pool, rep.val) && isConstExpr(pool, rep.count),
        .Object => |range| {
            const fids = pool.getIdSlice(range);
            let i: usize = 0;
            while (i < fids.len) : (i += 1) {
                if (!isConstExpr(pool, pool.getObjectField(fids[i]).val)) return false;
            }
            return true;
        },
        .Dict => |range| {
            const fids = pool.getIdSlice(range);
            let i: usize = 0;
            while (i < fids.len) : (i += 1) {
                if (!isConstExpr(pool, pool.getObjectField(fids[i]).val)) return false;
            }
            return true;
        },
        .Neg => |inner| return isConstExpr(pool, inner),
        .BitNot => |inner| return isConstExpr(pool, inner),
        .Bin => |b| return isConstExpr(pool, b.left) && isConstExpr(pool, b.right),
        else => return false,
    }
}

pub fn isValueStruct(pool: *AstPool, source: []const u8, cls: Class): bool {
    const m_ids = pool.getIdSlice(cls.meta);
    let i: usize = 0;
    while (i < m_ids.len) : (i += 1) {
        const name = pool.identText(source, pool.getMetaItem(m_ids[i]).name);
        if (std.mem.eql(u8, name, "value") || std.mem.eql(u8, name, "packed") || std.mem.eql(u8, name, "extern")) {
            return true;
        }
    }
    return false;
}

fn idAt(pool: *AstPool, range: IdRange, idx: usize): u32 {
    return pool.extra_ids.items[(range.start as usize) + idx];
}

fn hasMetaName(pool: *AstPool, source: []const u8, meta_range: IdRange, target_name: []const u8): bool {
    const m_ids = pool.getIdSlice(meta_range);
    let i: usize = 0;
    while (i < m_ids.len) : (i += 1) {
        if (std.mem.eql(u8, pool.identText(source, pool.getMetaItem(m_ids[i]).name), target_name)) return true;
    }
    return false;
}

fn toLowerOwned(alloc: std.mem.Allocator, s: []const u8): RaiiColError!OwnedBytes {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        out.appendByte(if (c >= 'A' && c <= 'Z') (c + 32) else c)?;
    }
    return out;
}

// ============================================================================
// Meta / Decorator / Macro Definition Registration & Validation
// ============================================================================

pub fn registerMetaDef(az: *Analyzer, m: MetaDef): RaiiColError!bool {
    if (!validateMetaItems(az, m.meta, "meta")?) return false;

    let targets = ManagedVec<SemaStr>.init(az.alloc);
    let is_once = false;

    const m_ids = az.pool.getIdSlice(m.meta);
    let i: usize = 0;
    while (i < m_ids.len) : (i += 1) {
        const item = az.pool.getMetaItem(m_ids[i]);
        let lname = toLowerOwned(az.alloc, az.pool.identText(az.source, item.name))?;
        if (std.mem.eql(u8, lname.asSlice(), "target")) {
            const args = az.pool.getIdSlice(item.args);
            let j: usize = 0;
            while (j < args.len) : (j += 1) {
                const expr_id = switch (az.pool.getMetaArg(args[j])) {
                    .Positional => |e| e,
                    .Named => |na| na.val,
                };
                if (expr_id != NO_NODE) {
                    switch (az.pool.getExpr(expr_id)) {
                        .Ident => |id| {
                            let lt = toLowerOwned(az.alloc, az.pool.identText(az.source, id))?;
                            targets.push(az.ty_pool.internStr(lt.asSlice())?)?;
                        },
                        else => {},
                    }
                }
            }
        } else if (std.mem.eql(u8, lname.asSlice(), "once")) {
            is_once = true;
        }
    }

    if (targets.len == 0) {
        const defaults: [6]([]const u8) = [ "class", "struct", "function", "method", "field", "param" ];
        let di: usize = 0;
        while (di < defaults.len) : (di += 1) {
            targets.push(az.ty_pool.internStr(defaults[di])?)?;
        }
    }

    const range = az.ty_pool.pushStrList(targets.asSlice())?;
    az.meta_defs.put(az.pool.identText(az.source, m.ident), MetaDefInfo{
        allowed_targets: range,
        is_once: is_once,
    })?;
    return true;
}

pub fn registerDecDef(az: *Analyzer, did: DecDefId): RaiiColError!void {
    const d = az.pool.getDecDef(did);
    const dname = az.pool.identText(az.source, d.ident);
    az.dec_defs.put(dname, did)?;
    const p_ids = az.pool.getIdSlice(d.params);
    let p_tys = ManagedVec<SemaTypeId>.init(az.alloc);
    let i: usize = 0;
    while (i < p_ids.len) : (i += 1) {
        p_tys.push(az.astTypeToSemaType(az.pool.getParam(p_ids[i]).ty)?)?;
    }
    const ret_ty = if (d.return_type != NO_NODE) az.astTypeToSemaType(d.return_type)? else NO_SEMA_TYPE;
    const idx = az.func_sigs.len as u32;
    az.func_sigs.push(FuncSig{
        name: az.ty_pool.internStr(dname)?,
        params: az.ty_pool.pushTypeList(p_tys.asSlice())?,
        ret: ret_ty,
        span: d.span,
    })?;
    az.define(dname, SymbolKind{ Func: idx }, d.ident.span)?;
}

pub fn registerMacroDef(az: *Analyzer, mid: MacroDefId): RaiiColError!void {
    const m = az.pool.getMacroDef(mid);
    const mname = az.pool.identText(az.source, m.ident);
    az.macro_defs.put(mname, mid)?;
    const p_ids = az.pool.getIdSlice(m.params);
    let p_tys = ManagedVec<SemaTypeId>.init(az.alloc);
    let i: usize = 0;
    while (i < p_ids.len) : (i += 1) {
        p_tys.push(az.astTypeToSemaType(az.pool.getParam(p_ids[i]).ty)?)?;
    }
    const idx = az.func_sigs.len as u32;
    az.func_sigs.push(FuncSig{
        name: az.ty_pool.internStr(mname)?,
        params: az.ty_pool.pushTypeList(p_tys.asSlice())?,
        ret: TY_VOID,
        span: m.span,
    })?;
    az.define(mname, SymbolKind{ Func: idx }, m.ident.span)?;
}

fn targetMatchesMeta(az: *Analyzer, allowed: []const SemaStr, target: []const u8): bool {
    let i: usize = 0;
    while (i < allowed.len) : (i += 1) {
        const a = az.ty_pool.strSlice(allowed[i]);
        if (std.mem.eql(u8, a, target)) return true;
        if (std.mem.eql(u8, target, "struct") && std.mem.eql(u8, a, "class")) return true;
        if (std.mem.eql(u8, target, "class") && std.mem.eql(u8, a, "struct")) return true;
        if (std.mem.eql(u8, target, "method") && std.mem.eql(u8, a, "function")) return true;
        if (std.mem.eql(u8, target, "function") && std.mem.eql(u8, a, "method")) return true;
    }
    return false;
}

pub fn validateMetaItems(az: *Analyzer, meta_range: IdRange, target: []const u8): RaiiColError!bool {
    const items = az.pool.getIdSlice(meta_range);
    let counts = ManagedStringMap<u32>.init(az.alloc);
    let first_spans = ManagedStringMap<Span>.init(az.alloc);

    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        const item = az.pool.getMetaItem(items[i]);
        const name = az.pool.identText(az.source, item.name);
        const prev = counts.get(name) orelse 0;
        counts.put(name, prev + 1)?;
        if (prev == 0) first_spans.put(name, item.span)?;

        // Attributes with non-const / expression arguments
        if (std.mem.eql(u8, name, "pre")
            || std.mem.eql(u8, name, "ret")
            || std.mem.eql(u8, name, "arena")
            || std.mem.eql(u8, name, "json")
            || std.mem.eql(u8, name, "json_ignore")
            || std.mem.eql(u8, name, "cfg"))
        {
            continue;
        }

        // Validate all meta args are compile-time constants
        const args = az.pool.getIdSlice(item.args);
        let ai: usize = 0;
        while (ai < args.len) : (ai += 1) {
            const expr_id = switch (az.pool.getMetaArg(args[ai])) {
                .Positional => |e| e,
                .Named => |na| na.val,
            };
            if (!isConstExpr(az.pool, expr_id)) {
                let msg = OwnedBytes.init(az.alloc);
                msg.appendFmt("Argument to meta '@{s}' must be a compile-time constant", .{name})?;
                emitMetaError(az, msg.asSlice(), item.span, "pass a literal or compile-time constant expression.")?;
                return false;
            }
        }

        if (az.macro_defs.contains(name)) {
            const ok = std.mem.eql(u8, target, "class")
                || std.mem.eql(u8, target, "struct")
                || std.mem.eql(u8, target, "enum");
            if (!ok) {
                let msg = OwnedBytes.init(az.alloc);
                msg.appendFmt("Macro '@{s}' can only be applied to class, struct, enum, but was applied to {s}", .{ name, target })?;
                emitMetaError(az, msg.asSlice(), item.span, "apply derive macros only on class, struct, or enum declarations.")?;
                return false;
            }
        } else if (az.dec_defs.contains(name)) {
            const ok = std.mem.eql(u8, target, "method") || std.mem.eql(u8, target, "function");
            if (!ok) {
                let msg = OwnedBytes.init(az.alloc);
                msg.appendFmt("Decorator '@{s}' can only be applied to method, function, but was applied to {s}", .{ name, target })?;
                emitMetaError(az, msg.asSlice(), item.span, "apply decorators only on functions or methods.")?;
                return false;
            }
        } else if (def := az.meta_defs.get(name)) {
            const allowed = az.ty_pool.getStrList(def.allowed_targets);
            if (!targetMatchesMeta(az, allowed, target)) {
                let allowed_buf = OwnedBytes.init(az.alloc);
                let ti: usize = 0;
                while (ti < allowed.len) : (ti += 1) {
                    if (ti > 0) allowed_buf.appendSlice(", ")?;
                    allowed_buf.appendSlice(az.ty_pool.strSlice(allowed[ti]))?;
                }
                let msg = OwnedBytes.init(az.alloc);
                msg.appendFmt("Meta '@{s}' can only be applied to {s}, but was applied to {s}", .{ name, allowed_buf.asSlice(), target })?;
                emitMetaError(az, msg.asSlice(), item.span, "check the @target(...) declaration on this meta attribute.")?;
                return false;
            }
        }
    }

    // Duplicate `@once` check
    const sc = counts.slotCount();
    let si: usize = 0;
    while (si < sc) : (si += 1) {
        if (!counts.isOccupied(si)) continue;
        const cnt = counts.valueAt(si);
        if (cnt > 1) {
            const mname = counts.keyAt(si);
            if (def := az.meta_defs.get(mname)) {
                if (def.is_once) {
                    const sp = first_spans.get(mname) orelse Span.empty();
                    let msg = OwnedBytes.init(az.alloc);
                    msg.appendFmt("Meta '@{s}' is marked with '@once' and cannot be applied multiple times", .{mname})?;
                    emitMetaError(az, msg.asSlice(), sp, "remove the duplicate attribute.")?;
                    return false;
                }
            }
        }
    }
    return true;
}

// ============================================================================
// AST Synthesis Helpers for Derive Macro Expansion
// ============================================================================

fn mkStrExpr(pool: *AstPool, text: []const u8): RaiiColError!ExprId {
    const sref = pool.internStr(text)?;
    return pool.pushExpr(Expr{ Lit: Lit{ Str: sref } });
}

fn mkIdentExpr(pool: *AstPool, text: []const u8): RaiiColError!ExprId {
    const id = pool.makeIdent(Span.empty(), text)?;
    return pool.pushExpr(Expr{ Ident: id });
}

fn mkFieldAccess(pool: *AstPool, obj_name: []const u8, prop: Ident): RaiiColError!ExprId {
    const obj = mkIdentExpr(pool, obj_name)?;
    const mem_id = pool.pushMemberExpr(MemberExpr{ span: Span.empty(), obj: obj, prop: prop })?;
    return pool.pushExpr(Expr{ Member: mem_id });
}

fn mkAddExpr(pool: *AstPool, left: ExprId, right: ExprId): RaiiColError!ExprId {
    return pool.pushExpr(Expr{
        Bin: BinExpr{ span: Span.empty(), op: BinaryOp.Add, left: left, right: right },
    });
}

fn mkBuiltinExpr(pool: *AstPool, bname: []const u8, args: []const ExprId): RaiiColError!ExprId {
    const sref = pool.internStr(bname)?;
    const range = pool.pushIdList(args)?;
    return pool.pushExpr(Expr{ Builtin: BuiltinCall{ span: Span.empty(), name: sref, args: range } });
}

fn mkReturnFn(
    pool: *AstPool,
    name: []const u8,
    params: []const u32,
    ret_ty: TypeId,
    ret_expr: ExprId,
    is_static: bool,
): RaiiColError!FuncId {
    const ret_stmt = pool.pushStmt(Stmt{ Return: ReturnStmt{ span: Span.empty(), arg: ret_expr } })?;
    const body_ids: [1]u32 = [ret_stmt];
    const body_range = pool.pushIdList(&body_ids)?;
    const param_range = pool.pushIdList(params)?;
    return pool.pushFunc(Function{
        span: Span.empty(),
        ident: pool.makeIdent(Span.empty(), name)?,
        params: param_range,
        return_type: ret_ty,
        body: BlockStmt{ span: Span.empty(), body: body_range },
        is_static: is_static,
        is_pub: true,
    });
}

fn extractFirstMetaStrArg(pool: *AstPool, source: []const u8, meta_item: MetaItem): ([]const u8)? {
    const args = pool.getIdSlice(meta_item.args);
    if (args.len == 0) return null;
    const eid = switch (pool.getMetaArg(args[0])) {
        .Positional => |e| e,
        .Named => |na| na.val,
    };
    if (eid == NO_NODE) return null;
    switch (pool.getExpr(eid)) {
        .Lit => |lit| {
            switch (lit) {
                .Str => |sref| return pool.strSlice(source, sref),
                else => return null,
            }
        },
        else => return null,
    }
}

fn hasMethodNamed(pool: *AstPool, source: []const u8, methods_range: IdRange, name: []const u8): bool {
    const mids = pool.getIdSlice(methods_range);
    let i: usize = 0;
    while (i < mids.len) : (i += 1) {
        if (std.mem.eql(u8, pool.identText(source, pool.getFunc(mids[i]).ident), name)) return true;
    }
    return false;
}

// ============================================================================
// Class & Enum Derive Macro Generators (1:1 parity with `macros.rs`)
// ============================================================================

fn deriveEnumClone(az: *Analyzer, en: EnumDecl): RaiiColError!FuncId {
    const ret_ty = az.pool.pushType(TypeNode{ Ref: en.ident })?;
    const ret_expr = mkIdentExpr(az.pool, "_")?;
    return mkReturnFn(az.pool, "clone", &.{}, ret_ty, ret_expr, false);
}

fn deriveEnumEq(az: *Analyzer, en: EnumDecl): RaiiColError!FuncId {
    const args: [2]ExprId = [ mkIdentExpr(az.pool, "_")?, mkIdentExpr(az.pool, "__cp_other")? ];
    const ret_expr = mkBuiltinExpr(az.pool, "@eql_raw", &args)?;
    const p_ty = az.pool.pushType(TypeNode{ Ref: en.ident })?;
    const p_id = az.pool.pushParam(Param{
        span: Span.empty(),
        ident: az.pool.makeIdent(Span.empty(), "__cp_other")?,
        ty: p_ty,
    })?;
    const params: [1]u32 = [p_id];
    const ret_ty = az.pool.pushType(TypeNode.Bool)?;
    return mkReturnFn(az.pool, "eq", &params, ret_ty, ret_expr, false);
}

fn deriveEnumCmp(az: *Analyzer, en: EnumDecl): RaiiColError!FuncId {
    const args: [2]ExprId = [ mkIdentExpr(az.pool, "_")?, mkIdentExpr(az.pool, "__cp_other")? ];
    const ret_expr = mkBuiltinExpr(az.pool, "@cmp_raw", &args)?;
    const p_ty = az.pool.pushType(TypeNode{ Ref: en.ident })?;
    const p_id = az.pool.pushParam(Param{
        span: Span.empty(),
        ident: az.pool.makeIdent(Span.empty(), "__cp_other")?,
        ty: p_ty,
    })?;
    const params: [1]u32 = [p_id];
    const ret_ty = az.pool.pushType(TypeNode.I32)?;
    return mkReturnFn(az.pool, "cmp", &params, ret_ty, ret_expr, false);
}

fn deriveEnumHash(az: *Analyzer): RaiiColError!FuncId {
    const args: [1]ExprId = [mkIdentExpr(az.pool, "_")?];
    const ret_expr = mkBuiltinExpr(az.pool, "@hash_raw", &args)?;
    const ret_ty = az.pool.pushType(TypeNode.USize)?;
    return mkReturnFn(az.pool, "hash", &.{}, ret_ty, ret_expr, false);
}

fn deriveEnumToString(az: *Analyzer, fn_name: []const u8): RaiiColError!FuncId {
    const args: [1]ExprId = [mkIdentExpr(az.pool, "_")?];
    const ret_expr = mkBuiltinExpr(az.pool, "@tagName", &args)?;
    const ret_ty = az.pool.pushType(TypeNode.String)?;
    return mkReturnFn(az.pool, fn_name, &.{}, ret_ty, ret_expr, false);
}

fn deriveEnumJson(az: *Analyzer): RaiiColError!FuncId {
    const args: [1]ExprId = [mkIdentExpr(az.pool, "_")?];
    const tag_expr = mkBuiltinExpr(az.pool, "@tagName", &args)?;
    const inner = mkAddExpr(az.pool, tag_expr, mkStrExpr(az.pool, "\"")?)?;
    const ret_expr = mkAddExpr(az.pool, mkStrExpr(az.pool, "\"")?, inner)?;
    const ret_ty = az.pool.pushType(TypeNode.String)?;
    return mkReturnFn(az.pool, "toJson", &.{}, ret_ty, ret_expr, false);
}

fn deriveEnumDefault(az: *Analyzer, en: EnumDecl): RaiiColError!FuncId {
    const args: [1]ExprId = [az.pool.pushExpr(Expr{ Ident: en.ident })?];
    const ret_expr = mkBuiltinExpr(az.pool, "@cp_default_raw", &args)?;
    const ret_ty = az.pool.pushType(TypeNode{ Ref: en.ident })?;
    return mkReturnFn(az.pool, "default", &.{}, ret_ty, ret_expr, true);
}

fn deriveClassClone(az: *Analyzer, cls: Class): RaiiColError!FuncId {
    let ret_expr: ExprId = NO_NODE;
    if (isValueStruct(az.pool, az.source, cls)) {
        const args: [1]ExprId = [mkIdentExpr(az.pool, "_")?];
        ret_expr = mkBuiltinExpr(az.pool, "@cp_clone", &args)?;
    } else {
        const fids = az.pool.getIdSlice(cls.fields);
        let args = ManagedVec<ExprId>.init(az.alloc);
        let i: usize = 0;
        while (i < fids.len) : (i += 1) {
            const f: Field = az.pool.getField(fids[i]);
            if (f.is_static) continue;
            args.push(mkFieldAccess(az.pool, "_", f.ident)?)?;
        }
        const callee = az.pool.pushExpr(Expr{ Ident: cls.ident })?;
        const arg_range = az.pool.pushIdList(args.asSlice())?;
        ret_expr = az.pool.pushExpr(Expr{
            New: CallExpr{ span: Span.empty(), callee: callee, args: arg_range, is_comptime: false },
        })?;
    }
    const ret_ty = az.pool.pushType(TypeNode{ Ref: cls.ident })?;
    return mkReturnFn(az.pool, "clone", &.{}, ret_ty, ret_expr, false);
}

fn deriveClassDefault(az: *Analyzer, cls: Class): RaiiColError!FuncId {
    let ret_expr: ExprId = NO_NODE;
    if (isValueStruct(az.pool, az.source, cls)) {
        const args: [1]ExprId = [az.pool.pushExpr(Expr{ Ident: cls.ident })?];
        ret_expr = mkBuiltinExpr(az.pool, "@cp_default_raw", &args)?;
    } else {
        const fids = az.pool.getIdSlice(cls.fields);
        let args = ManagedVec<ExprId>.init(az.alloc);
        let i: usize = 0;
        while (i < fids.len) : (i += 1) {
            const f: Field = az.pool.getField(fids[i]);
            if (f.is_static) continue;
            const dval = switch (az.pool.getType(f.ty)) {
                .I8, .I16, .I32, .I64, .I128, .ISize, .U8, .U16, .U32, .U64, .U128, .USize => az.pool.pushExpr(Expr{ Lit: Lit{ Int: 0 } })?,
                .F32, .F64 => az.pool.pushExpr(Expr{ Lit: Lit{ Float: 0.0 } })?,
                .Bool => az.pool.pushExpr(Expr{ Lit: Lit{ Bool: false } })?,
                .String => mkStrExpr(az.pool, "")?,
                .Array => az.pool.pushExpr(Expr{ Array: IdRange.empty() })?,
                else => az.pool.pushExpr(Expr{ Lit: Lit.Null })?,
            };
            args.push(dval)?;
        }
        const callee = az.pool.pushExpr(Expr{ Ident: cls.ident })?;
        const arg_range = az.pool.pushIdList(args.asSlice())?;
        ret_expr = az.pool.pushExpr(Expr{
            New: CallExpr{ span: Span.empty(), callee: callee, args: arg_range, is_comptime: false },
        })?;
    }
    const ret_ty = az.pool.pushType(TypeNode{ Ref: cls.ident })?;
    return mkReturnFn(az.pool, "default", &.{}, ret_ty, ret_expr, true);
}

fn deriveClassEq(az: *Analyzer, cls: Class): RaiiColError!FuncId {
    let stmts = ManagedVec<StmtId>.init(az.alloc);
    let i: usize = 0;
    while (i < (cls.fields.len as usize)) : (i += 1) {
        const f: Field = az.pool.getField(idAt(az.pool, cls.fields, i));
        if (f.is_static) continue;
        const eq_args: [2]ExprId = [
            mkFieldAccess(az.pool, "_", f.ident)?,
            mkFieldAccess(az.pool, "__cp_other", f.ident)?,
        ];
        const eq_call = mkBuiltinExpr(az.pool, "@eql", &eq_args)?;
        const not_args: [1]ExprId = [eq_call];
        const not_eq = mkBuiltinExpr(az.pool, "@not", &not_args)?;
        const false_lit = az.pool.pushExpr(Expr{ Lit: Lit{ Bool: false } })?;
        const ret_false = az.pool.pushStmt(Stmt{ Return: ReturnStmt{ span: Span.empty(), arg: false_lit } })?;
        const if_id = az.pool.pushIfStmt(IfStmt{ span: Span.empty(), cond: not_eq, cons: ret_false })?;
        stmts.push(az.pool.pushStmt(Stmt{ If: if_id })?)?;
    }
    const true_lit = az.pool.pushExpr(Expr{ Lit: Lit{ Bool: true } })?;
    stmts.push(az.pool.pushStmt(Stmt{ Return: ReturnStmt{ span: Span.empty(), arg: true_lit } })?)?;
    const p_ty = az.pool.pushType(TypeNode{ Ref: cls.ident })?;
    const p_id = az.pool.pushParam(Param{
        span: Span.empty(),
        ident: az.pool.makeIdent(Span.empty(), "__cp_other")?,
        ty: p_ty,
    })?;
    const params: [1]u32 = [p_id];
    const ret_ty = az.pool.pushType(TypeNode.Bool)?;
    return az.pool.pushFunc(Function{
        span: Span.empty(),
        ident: az.pool.makeIdent(Span.empty(), "eq")?,
        params: az.pool.pushIdList(&params)?,
        return_type: ret_ty,
        body: BlockStmt{ span: Span.empty(), body: az.pool.pushIdList(stmts.asSlice())? },
        is_pub: true,
    });
}

fn deriveClassCmp(az: *Analyzer, cls: Class): RaiiColError!FuncId {
    let stmts = ManagedVec<StmtId>.init(az.alloc);
    let non_static_idx: usize = 0;
    let i: usize = 0;
    while (i < (cls.fields.len as usize)) : (i += 1) {
        const f: Field = az.pool.getField(idAt(az.pool, cls.fields, i));
        if (f.is_static) continue;
        let vname = OwnedBytes.init(az.alloc);
        vname.appendFmt("__cp_cmp_{d}", .{non_static_idx})?;
        non_static_idx += 1;
        const cmp_var = az.pool.makeIdent(Span.empty(), vname.asSlice())?;
        const cmp_args: [2]ExprId = [
            mkFieldAccess(az.pool, "_", f.ident)?,
            mkFieldAccess(az.pool, "__cp_other", f.ident)?,
        ];
        const cmp_call = mkBuiltinExpr(az.pool, "@cmp", &cmp_args)?;
        const pat_id = az.pool.pushPattern(Pattern{ Ident: cmp_var })?;
        const i32_ty = az.pool.pushType(TypeNode.I32)?;
        const vd_id = az.pool.pushVarDecl(VarDecl{
            span: Span.empty(),
            kind: VarDeclKind.Const,
            pat: pat_id,
            ty: i32_ty,
            init_expr: cmp_call,
        })?;
        stmts.push(az.pool.pushStmt(Stmt{ Var: vd_id })?)?;
        const cmp_ref = az.pool.pushExpr(Expr{ Ident: cmp_var })?;
        const zero_lit = az.pool.pushExpr(Expr{ Lit: Lit{ Int: 0 } })?;
        const neq = az.pool.pushExpr(Expr{
            Bin: BinExpr{ span: Span.empty(), op: BinaryOp.NotEq, left: cmp_ref, right: zero_lit },
        })?;
        const ret_cmp = az.pool.pushStmt(Stmt{
            Return: ReturnStmt{ span: Span.empty(), arg: az.pool.pushExpr(Expr{ Ident: cmp_var })? },
        })?;
        const if_id = az.pool.pushIfStmt(IfStmt{ span: Span.empty(), cond: neq, cons: ret_cmp })?;
        stmts.push(az.pool.pushStmt(Stmt{ If: if_id })?)?;
    }
    const zero_ret = az.pool.pushExpr(Expr{ Lit: Lit{ Int: 0 } })?;
    stmts.push(az.pool.pushStmt(Stmt{ Return: ReturnStmt{ span: Span.empty(), arg: zero_ret } })?)?;
    const p_ty = az.pool.pushType(TypeNode{ Ref: cls.ident })?;
    const p_id = az.pool.pushParam(Param{
        span: Span.empty(),
        ident: az.pool.makeIdent(Span.empty(), "__cp_other")?,
        ty: p_ty,
    })?;
    const params: [1]u32 = [p_id];
    const ret_ty = az.pool.pushType(TypeNode.I32)?;
    return az.pool.pushFunc(Function{
        span: Span.empty(),
        ident: az.pool.makeIdent(Span.empty(), "cmp")?,
        params: az.pool.pushIdList(&params)?,
        return_type: ret_ty,
        body: BlockStmt{ span: Span.empty(), body: az.pool.pushIdList(stmts.asSlice())? },
        is_pub: true,
    });
}

fn deriveClassHash(az: *Analyzer, cls: Class): RaiiColError!FuncId {
    const fids = az.pool.getIdSlice(cls.fields);
    let args = ManagedVec<ExprId>.init(az.alloc);
    let i: usize = 0;
    while (i < fids.len) : (i += 1) {
        const f: Field = az.pool.getField(fids[i]);
        if (f.is_static) continue;
        args.push(mkFieldAccess(az.pool, "_", f.ident)?)?;
    }
    const ret_expr = mkBuiltinExpr(az.pool, "@hash", args.asSlice())?;
    const ret_ty = az.pool.pushType(TypeNode.USize)?;
    return mkReturnFn(az.pool, "hash", &.{}, ret_ty, ret_expr, false);
}

fn deriveClassJson(az: *Analyzer, cls: Class): RaiiColError!FuncId {
    const fids = az.pool.getIdSlice(cls.fields);
    let active_fids = ManagedVec<u32>.init(az.alloc);
    let active_keys = ManagedVec<SemaStr>.init(az.alloc);
    let i: usize = 0;
    while (i < fids.len) : (i += 1) {
        const f: Field = az.pool.getField(fids[i]);
        if (f.is_static) continue;
        if (hasMetaName(az.pool, az.source, f.meta, "json_ignore")) continue;
        let key_name = az.pool.identText(az.source, f.ident);
        const fmetas = az.pool.getIdSlice(f.meta);
        let mi: usize = 0;
        while (mi < fmetas.len) : (mi += 1) {
            const fm = az.pool.getMetaItem(fmetas[mi]);
            if (std.mem.eql(u8, az.pool.identText(az.source, fm.name), "json")) {
                if (alias := extractFirstMetaStrArg(az.pool, az.source, fm)) key_name = alias;
            }
        }
        active_fids.push(fids[i])?;
        active_keys.push(az.ty_pool.internStr(key_name)?)?;
    }

    let ret_expr: ExprId = NO_NODE;
    if (active_fids.len == 0) {
        ret_expr = mkStrExpr(az.pool, "{}")?;
    } else {
        let expr = mkStrExpr(az.pool, "{")?;
        let idx: usize = 0;
        while (idx < active_fids.len) : (idx += 1) {
            const f: Field = az.pool.getField(active_fids.items[idx]);
            const kname = az.ty_pool.strSlice(active_keys.items[idx]);
            let prefix = OwnedBytes.init(az.alloc);
            if (idx == 0) {
                prefix.appendFmt("\"{s}\":", .{kname})?;
            } else {
                prefix.appendFmt(",\"{s}\":", .{kname})?;
            }
            expr = mkAddExpr(az.pool, expr, mkStrExpr(az.pool, prefix.asSlice())?)?;
            const facc = mkFieldAccess(az.pool, "_", f.ident)?;
            let val_expr = facc;
            switch (az.pool.getType(f.ty)) {
                .String => {
                    const inner = mkAddExpr(az.pool, facc, mkStrExpr(az.pool, "\"")?)?;
                    val_expr = mkAddExpr(az.pool, mkStrExpr(az.pool, "\"")?, inner)?;
                },
                .Ref => |rid| {
                    const rname = az.pool.identText(az.source, rid);
                    if (cidx := az.classes.get(rname)) {
                        const rc = az.class_infos.items[cidx as usize];
                        let has_json = rc.has_json_macro;
                        if (!has_json) {
                            const mns = az.ty_pool.getStrList(rc.method_names);
                            let j: usize = 0;
                            while (j < mns.len) : (j += 1) {
                                if (std.mem.eql(u8, az.ty_pool.strSlice(mns[j]), "toJson")) {
                                    has_json = true;
                                    break;
                                }
                            }
                        }
                        if (has_json) {
                            const to_json_mem = az.pool.pushMemberExpr(MemberExpr{
                                span: Span.empty(),
                                obj: facc,
                                prop: az.pool.makeIdent(Span.empty(), "toJson")?,
                            })?;
                            const callee = az.pool.pushExpr(Expr{ Member: to_json_mem })?;
                            val_expr = az.pool.pushExpr(Expr{
                                Call: CallExpr{ span: Span.empty(), callee: callee, args: IdRange.empty() },
                            })?;
                        }
                    }
                },
                else => {},
            }
            expr = mkAddExpr(az.pool, expr, val_expr)?;
        }
        ret_expr = mkAddExpr(az.pool, expr, mkStrExpr(az.pool, "}")?)?;
    }
    const ret_ty = az.pool.pushType(TypeNode.String)?;
    return mkReturnFn(az.pool, "toJson", &.{}, ret_ty, ret_expr, false);
}

fn deriveClassTable(az: *Analyzer, cls: Class, meta_item: MetaItem): RaiiColError!FuncId {
    let lower_buf = toLowerOwned(az.alloc, az.pool.identText(az.source, cls.ident))?;
    const table_name = extractFirstMetaStrArg(az.pool, az.source, meta_item) orelse lower_buf.asSlice();
    const ret_expr = mkStrExpr(az.pool, table_name)?;
    const ret_ty = az.pool.pushType(TypeNode.String)?;
    return mkReturnFn(az.pool, "getTableName", &.{}, ret_ty, ret_expr, false);
}

fn deriveClassToString(az: *Analyzer, cls: Class, fn_name: []const u8): RaiiColError!FuncId {
    let head = OwnedBytes.init(az.alloc);
    head.appendFmt("{s}(", .{az.pool.identText(az.source, cls.ident)})?;
    let expr = mkStrExpr(az.pool, head.asSlice())?;
    const fids = az.pool.getIdSlice(cls.fields);
    let idx: usize = 0;
    let i: usize = 0;
    while (i < fids.len) : (i += 1) {
        const f: Field = az.pool.getField(fids[i]);
        if (f.is_static) continue;
        let prefix = OwnedBytes.init(az.alloc);
        if (idx == 0) {
            prefix.appendFmt("{s}=", .{az.pool.identText(az.source, f.ident)})?;
        } else {
            prefix.appendFmt(", {s}=", .{az.pool.identText(az.source, f.ident)})?;
        }
        idx += 1;
        expr = mkAddExpr(az.pool, expr, mkStrExpr(az.pool, prefix.asSlice())?)?;
        expr = mkAddExpr(az.pool, expr, mkFieldAccess(az.pool, "_", f.ident)?)?;
    }
    expr = mkAddExpr(az.pool, expr, mkStrExpr(az.pool, ")")?)?;
    const ret_ty = az.pool.pushType(TypeNode.String)?;
    return mkReturnFn(az.pool, fn_name, &.{}, ret_ty, expr, false);
}

// ============================================================================
// Custom Macro AST Substitution & Expansion
// ============================================================================

struct SubstPair {
    key: SemaStr = SemaStr.empty(),
    val: SemaStr = SemaStr.empty(),
}

fn evalMetaArgStr(az: *Analyzer, expr_id: ExprId, out: *OwnedBytes): RaiiColError!void {
    if (expr_id == NO_NODE) return;
    switch (az.pool.getExpr(expr_id)) {
        .Lit => |lit| {
            switch (lit) {
                .Str => |sref| out.appendSlice(az.pool.strSlice(az.source, sref))?,
                .Int => |n| out.appendFmt("{d}", .{n})?,
                .Float => |f| out.appendFmt("{d}", .{f})?,
                .Bool => |b| out.appendSlice(if (b) "true" else "false")?,
                else => {},
            }
        },
        .Ident => |id| out.appendSlice(az.pool.identText(az.source, id))?,
        else => {},
    }
}

fn applySubstStr(az: *Analyzer, input: []const u8, pairs: []const SubstPair): RaiiColError!OwnedBytes {
    let curr = OwnedBytes.init(az.alloc);
    curr.appendSlice(input)?;
    let pi: usize = 0;
    while (pi < pairs.len) : (pi += 1) {
        const k = az.ty_pool.strSlice(pairs[pi].key);
        if (k.len == 0) continue;
        const v = az.ty_pool.strSlice(pairs[pi].val);
        if (std.mem.indexOf(u8, curr.asSlice(), k) == null) continue;
        let next = OwnedBytes.init(az.alloc);
        const s = curr.asSlice();
        let pos: usize = 0;
        while (pos < s.len) {
            if (rel := std.mem.indexOf(u8, s[pos..], k)) {
                next.appendSlice(s[pos .. pos + rel])?;
                next.appendSlice(v)?;
                pos = pos + rel + k.len;
            } else {
                next.appendSlice(s[pos..])?;
                break;
            }
        }
        curr.clear();
        curr.appendSlice(next.asSlice())?;
    }
    return curr;
}

fn cloneSubstType(az: *Analyzer, tid: TypeId, pairs: []const SubstPair): RaiiColError!TypeId {
    if (tid == NO_NODE) return NO_NODE;
    switch (az.pool.getType(tid)) {
        .Ref => |id| {
            let replaced = applySubstStr(az, az.pool.identText(az.source, id), pairs)?;
            const txt = replaced.asSlice();
            if (std.mem.eql(u8, txt, "string")) return az.pool.pushType(TypeNode.String);
            if (std.mem.eql(u8, txt, "i32")) return az.pool.pushType(TypeNode.I32);
            if (std.mem.eql(u8, txt, "u32")) return az.pool.pushType(TypeNode.U32);
            if (std.mem.eql(u8, txt, "i64")) return az.pool.pushType(TypeNode.I64);
            if (std.mem.eql(u8, txt, "u64")) return az.pool.pushType(TypeNode.U64);
            if (std.mem.eql(u8, txt, "i128")) return az.pool.pushType(TypeNode.I128);
            if (std.mem.eql(u8, txt, "u128")) return az.pool.pushType(TypeNode.U128);
            if (std.mem.eql(u8, txt, "f32")) return az.pool.pushType(TypeNode.F32);
            if (std.mem.eql(u8, txt, "f64")) return az.pool.pushType(TypeNode.F64);
            if (std.mem.eql(u8, txt, "usize")) return az.pool.pushType(TypeNode.USize);
            if (std.mem.eql(u8, txt, "bool")) return az.pool.pushType(TypeNode.Bool);
            if (std.mem.eql(u8, txt, "void")) return az.pool.pushType(TypeNode.Void);
            return az.pool.pushType(TypeNode{ Ref: az.pool.makeIdent(id.span, txt)? });
        },
        .BorrowType => |bt| {
            const ni = cloneSubstType(az, bt.inner, pairs)?;
            return az.pool.pushType(TypeNode{
                BorrowType: BorrowTypeNode{ inner: ni, is_mut: bt.is_mut, lifetimes: bt.lifetimes },
            });
        },
        .Optional => |inner| return az.pool.pushType(TypeNode{ Optional: cloneSubstType(az, inner, pairs)? }),
        .Array => |inner| return az.pool.pushType(TypeNode{ Array: cloneSubstType(az, inner, pairs)? }),
        else => return tid,
    }
}

fn cloneSubstExpr(az: *Analyzer, eid: ExprId, pairs: []const SubstPair): RaiiColError!ExprId {
    if (eid == NO_NODE) return NO_NODE;
    switch (az.pool.getExpr(eid)) {
        .Ident => |id| {
            let rep = applySubstStr(az, az.pool.identText(az.source, id), pairs)?;
            return az.pool.pushExpr(Expr{ Ident: az.pool.makeIdent(id.span, rep.asSlice())? });
        },
        .Member => |mid| {
            const m = az.pool.getMemberExpr(mid);
            const nobj = cloneSubstExpr(az, m.obj, pairs)?;
            let rep = applySubstStr(az, az.pool.identText(az.source, m.prop), pairs)?;
            const nmid = az.pool.pushMemberExpr(MemberExpr{
                span: m.span, obj: nobj, prop: az.pool.makeIdent(m.prop.span, rep.asSlice())?,
            })?;
            return az.pool.pushExpr(Expr{ Member: nmid });
        },
        .Bin => |b| {
            return az.pool.pushExpr(Expr{
                Bin: BinExpr{
                    span: b.span, op: b.op,
                    left: cloneSubstExpr(az, b.left, pairs)?,
                    right: cloneSubstExpr(az, b.right, pairs)?,
                },
            });
        },
        .Neg => |inner| return az.pool.pushExpr(Expr{ Neg: cloneSubstExpr(az, inner, pairs)? }),
        .BitNot => |inner| return az.pool.pushExpr(Expr{ BitNot: cloneSubstExpr(az, inner, pairs)? }),
        .Call => |c| {
            const nc = cloneSubstExpr(az, c.callee, pairs)?;
            let na = ManagedVec<ExprId>.init(az.alloc);
            let i: usize = 0;
            while (i < (c.args.len as usize)) : (i += 1) { na.push(cloneSubstExpr(az, idAt(az.pool, c.args, i), pairs)?)?; }
            return az.pool.pushExpr(Expr{
                Call: CallExpr{ span: c.span, callee: nc, args: az.pool.pushIdList(na.asSlice())?, is_comptime: c.is_comptime },
            });
        },
        .Lit => |lit| {
            switch (lit) {
                .Str => |sref| {
                    let rep = applySubstStr(az, az.pool.strSlice(az.source, sref), pairs)?;
                    return mkStrExpr(az.pool, rep.asSlice());
                },
                else => return eid,
            }
        },
        .Builtin => |b| {
            let na = ManagedVec<ExprId>.init(az.alloc);
            let i: usize = 0;
            while (i < (b.args.len as usize)) : (i += 1) { na.push(cloneSubstExpr(az, idAt(az.pool, b.args, i), pairs)?)?; }
            return az.pool.pushExpr(Expr{
                Builtin: BuiltinCall{ span: b.span, name: b.name, args: az.pool.pushIdList(na.asSlice())? },
            });
        },
        else => return eid,
    }
}

fn cloneSubstStmt(az: *Analyzer, sid: StmtId, pairs: []const SubstPair): RaiiColError!StmtId {
    if (sid == NO_NODE) return NO_NODE;
    switch (az.pool.getStmt(sid)) {
        .Expr => |e| return az.pool.pushStmt(Stmt{ Expr: cloneSubstExpr(az, e, pairs)? }),
        .Return => |r| {
            const na = if (r.arg != NO_NODE) cloneSubstExpr(az, r.arg, pairs)? else NO_NODE;
            return az.pool.pushStmt(Stmt{ Return: ReturnStmt{ span: r.span, arg: na } });
        },
        .If => |iid| {
            const ifs = az.pool.getIfStmt(iid);
            const ni = az.pool.pushIfStmt(IfStmt{
                span: ifs.span,
                cond: cloneSubstExpr(az, ifs.cond, pairs)?,
                cons: cloneSubstStmt(az, ifs.cons, pairs)?,
                alt: if (ifs.alt != NO_NODE) cloneSubstStmt(az, ifs.alt, pairs)? else NO_NODE,
                is_comptime: ifs.is_comptime,
                capture: ifs.capture,
                is_ptr_capture: ifs.is_ptr_capture,
            })?;
            return az.pool.pushStmt(Stmt{ If: ni });
        },
        .Block => |b| {
            let ns = ManagedVec<StmtId>.init(az.alloc);
            let i: usize = 0;
            while (i < (b.body.len as usize)) : (i += 1) { ns.push(cloneSubstStmt(az, idAt(az.pool, b.body, i), pairs)?)?; }
            return az.pool.pushStmt(Stmt{ Block: BlockStmt{ span: b.span, body: az.pool.pushIdList(ns.asSlice())? } });
        },
        .Var => |vid| {
            let v = az.pool.getVarDecl(vid);
            if (v.pat != NO_NODE) {
                switch (az.pool.getPattern(v.pat)) {
                    .Ident => |id| {
                        let rep = applySubstStr(az, az.pool.identText(az.source, id), pairs)?;
                        v.pat = az.pool.pushPattern(Pattern{ Ident: az.pool.makeIdent(id.span, rep.asSlice())? })?;
                    },
                    else => {},
                }
            }
            if (v.ty != NO_NODE) v.ty = cloneSubstType(az, v.ty, pairs)?;
            if (v.init_expr != NO_NODE) v.init_expr = cloneSubstExpr(az, v.init_expr, pairs)?;
            return az.pool.pushStmt(Stmt{ Var: az.pool.pushVarDecl(v)? });
        },
        else => return sid,
    }
}

fn cloneSubstFunc(az: *Analyzer, fid: FuncId, pairs: []const SubstPair): RaiiColError!FuncId {
    const f = az.pool.getFunc(fid);
    let nname = applySubstStr(az, az.pool.identText(az.source, f.ident), pairs)?;
    const nret = if (f.return_type != NO_NODE) cloneSubstType(az, f.return_type, pairs)? else NO_NODE;
    let np = ManagedVec<u32>.init(az.alloc);
    let i: usize = 0;
    while (i < (f.params.len as usize)) : (i += 1) {
        let p = az.pool.getParam(idAt(az.pool, f.params, i));
        let pname = applySubstStr(az, az.pool.identText(az.source, p.ident), pairs)?;
        p.ident = az.pool.makeIdent(p.ident.span, pname.asSlice())?;
        p.ty = cloneSubstType(az, p.ty, pairs)?;
        np.push(az.pool.pushParam(p)?)?;
    }
    let ns = ManagedVec<StmtId>.init(az.alloc);
    let si: usize = 0;
    while (si < (f.body.body.len as usize)) : (si += 1) {
        ns.push(cloneSubstStmt(az, idAt(az.pool, f.body.body, si), pairs)?)?;
    }
    return az.pool.pushFunc(Function{
        span: f.span,
        ident: az.pool.makeIdent(f.ident.span, nname.asSlice())?,
        generic_params: f.generic_params,
        params: az.pool.pushIdList(np.asSlice())?,
        return_type: nret,
        body: BlockStmt{ span: f.body.span, body: az.pool.pushIdList(ns.asSlice())? },
        is_async: f.is_async,
        is_static: f.is_static,
        is_unsafe: f.is_unsafe,
        meta: IdRange.empty(), // Macro hygiene!
        is_pub: f.is_pub,
    });
}

fn deriveCustomMacroMethods(
    az: *Analyzer,
    macro_name: []const u8,
    cls: Class,
    meta_item: MetaItem,
    out: *ManagedVec<FuncId>,
): RaiiColError!void {
    if (mid := az.macro_defs.get(macro_name)) {
        if (mid != NO_NODE) {
            const mdef = az.pool.getMacroDef(mid);
            const mmids = az.pool.getIdSlice(mdef.methods);
            if (mmids.len > 0) {
                let pairs = ManagedVec<SubstPair>.init(az.alloc);
                const cname = az.pool.identText(az.source, cls.ident);
                const cval = az.ty_pool.internStr(cname)?;
                pairs.push(SubstPair{ key: az.ty_pool.internStr("${target}")?, val: cval })?;
                pairs.push(SubstPair{ key: az.ty_pool.internStr("target")?, val: cval })?;

                const mpids = az.pool.getIdSlice(mdef.params);
                const margs = az.pool.getIdSlice(meta_item.args);
                let arg_idx: usize = 0;
                let pi: usize = 0;
                while (pi < mpids.len) : (pi += 1) {
                    const p = az.pool.getParam(mpids[pi]);
                    const pname = az.pool.identText(az.source, p.ident);
                    if (pi == 0 && (std.mem.eql(u8, pname, "target") || std.mem.eql(u8, pname, "this") || std.mem.eql(u8, pname, "_"))) {
                        continue;
                    }
                    let val_buf = OwnedBytes.init(az.alloc);
                    let found = false;
                    let ai: usize = 0;
                    while (ai < margs.len) : (ai += 1) {
                        switch (az.pool.getMetaArg(margs[ai])) {
                            .Named => |na| {
                                if (std.mem.eql(u8, az.pool.identText(az.source, na.name), pname)) {
                                    evalMetaArgStr(az, na.val, &val_buf)?;
                                    found = true;
                                    break;
                                }
                            },
                            else => {},
                        }
                    }
                    if (!found && arg_idx < margs.len) {
                        switch (az.pool.getMetaArg(margs[arg_idx])) {
                            .Positional => |pe| { evalMetaArgStr(az, pe, &val_buf)?; found = true; },
                            else => {},
                        }
                        arg_idx += 1;
                    }
                    if (found) {
                        const vs = az.ty_pool.internStr(val_buf.asSlice())?;
                        let k1 = OwnedBytes.init(az.alloc);
                        k1.appendFmt("${{{s}}}", .{pname})?;
                        let k2 = OwnedBytes.init(az.alloc);
                        k2.appendFmt("${s}", .{pname})?;
                        pairs.push(SubstPair{ key: az.ty_pool.internStr(k1.asSlice())?, val: vs })?;
                        pairs.push(SubstPair{ key: az.ty_pool.internStr(k2.asSlice())?, val: vs })?;
                        pairs.push(SubstPair{ key: az.ty_pool.internStr(pname)?, val: vs })?;
                    }
                }

                // Sort pairs descending by key length (insertion sort)
                let si: usize = 1;
                while (si < pairs.len) : (si += 1) {
                    const cur = pairs.items[si];
                    let sj: usize = si;
                    while (sj > 0 && pairs.items[sj - 1].key.len < cur.key.len) {
                        pairs.items[sj] = pairs.items[sj - 1];
                        sj -= 1;
                    }
                    pairs.items[sj] = cur;
                }

                let mi: usize = 0;
                while (mi < (mdef.methods.len as usize)) : (mi += 1) {
                    out.push(cloneSubstFunc(az, idAt(az.pool, mdef.methods, mi), pairs.asSlice())?)?;
                }
                return;
            }
        }
    }

    // Fallback: `get<MacroName>()` returning first string arg or macro_name
    let fn_name = OwnedBytes.init(az.alloc);
    fn_name.appendFmt("get{s}", .{macro_name})?;
    const ret_val = extractFirstMetaStrArg(az.pool, az.source, meta_item) orelse macro_name;
    const ret_ty = az.pool.pushType(TypeNode.String)?;
    out.push(mkReturnFn(az.pool, fn_name.asSlice(), &.{}, ret_ty, mkStrExpr(az.pool, ret_val)?, false)?)?;
}

fn expandSingleClassMacro(
    az: *Analyzer,
    macro_name: []const u8,
    cls: Class,
    meta_item: MetaItem,
    out: *ManagedVec<FuncId>,
): RaiiColError!void {
    if (std.mem.eql(u8, macro_name, "Json")) {
        out.push(deriveClassJson(az, cls)?)?;
    } else if (std.mem.eql(u8, macro_name, "Table")) {
        out.push(deriveClassTable(az, cls, meta_item)?)?;
    } else if (std.mem.eql(u8, macro_name, "ToString")) {
        out.push(deriveClassToString(az, cls, "toString")?)?;
    } else if (std.mem.eql(u8, macro_name, "Debug")) {
        out.push(deriveClassToString(az, cls, "toString")?)?;
        out.push(deriveClassToString(az, cls, "fmt_debug")?)?;
    } else if (std.mem.eql(u8, macro_name, "Copy") || std.mem.eql(u8, macro_name, "Clone")) {
        out.push(deriveClassClone(az, cls)?)?;
    } else if (std.mem.eql(u8, macro_name, "PartialEq") || std.mem.eql(u8, macro_name, "Eq")) {
        out.push(deriveClassEq(az, cls)?)?;
    } else if (std.mem.eql(u8, macro_name, "Comparable")) {
        out.push(deriveClassEq(az, cls)?)?;
        out.push(deriveClassCmp(az, cls)?)?;
    } else if (std.mem.eql(u8, macro_name, "Hash")) {
        out.push(deriveClassHash(az, cls)?)?;
    } else if (std.mem.eql(u8, macro_name, "Default")) {
        out.push(deriveClassDefault(az, cls)?)?;
    } else {
        deriveCustomMacroMethods(az, macro_name, cls, meta_item, out)?;
    }
}

fn expandSingleEnumMacro(
    az: *Analyzer,
    macro_name: []const u8,
    en: EnumDecl,
    out: *ManagedVec<FuncId>,
): RaiiColError!void {
    if (std.mem.eql(u8, macro_name, "Copy") || std.mem.eql(u8, macro_name, "Clone")) {
        out.push(deriveEnumClone(az, en)?)?;
    } else if (std.mem.eql(u8, macro_name, "PartialEq") || std.mem.eql(u8, macro_name, "Eq")) {
        out.push(deriveEnumEq(az, en)?)?;
    } else if (std.mem.eql(u8, macro_name, "Comparable")) {
        out.push(deriveEnumEq(az, en)?)?;
        out.push(deriveEnumCmp(az, en)?)?;
    } else if (std.mem.eql(u8, macro_name, "Hash")) {
        out.push(deriveEnumHash(az)?)?;
    } else if (std.mem.eql(u8, macro_name, "ToString")) {
        out.push(deriveEnumToString(az, "toString")?)?;
    } else if (std.mem.eql(u8, macro_name, "Debug")) {
        out.push(deriveEnumToString(az, "toString")?)?;
        out.push(deriveEnumToString(az, "fmt_debug")?)?;
    } else if (std.mem.eql(u8, macro_name, "Default")) {
        out.push(deriveEnumDefault(az, en)?)?;
    } else if (std.mem.eql(u8, macro_name, "Json")) {
        out.push(deriveEnumJson(az)?)?;
    }
}

fn generateMemberwiseInit(az: *Analyzer, cls: Class): RaiiColError!FuncId {
    const fids = az.pool.getIdSlice(cls.fields);
    let params = ManagedVec<u32>.init(az.alloc);
    let stmts = ManagedVec<StmtId>.init(az.alloc);
    let i: usize = 0;
    while (i < fids.len) : (i += 1) {
        const f: Field = az.pool.getField(fids[i]);
        const fty_node = az.pool.getType(f.ty);
        const is_move = fty_node == .Ref || fty_node == .BoxDyn;
        params.push(az.pool.pushParam(Param{
            span: Span.empty(),
            ident: f.ident,
            ty: f.ty,
            is_move: is_move,
        })?)?;
        const lhs = mkFieldAccess(az.pool, "_", f.ident)?;
        const rhs = az.pool.pushExpr(Expr{ Ident: f.ident })?;
        const assign = az.pool.pushExpr(Expr{
            Bin: BinExpr{ span: Span.empty(), op: BinaryOp.Assign, left: lhs, right: rhs },
        })?;
        stmts.push(az.pool.pushStmt(Stmt{ Expr: assign })?)?;
    }
    const void_ty = az.pool.pushType(TypeNode.Void)?;
    return az.pool.pushFunc(Function{
        span: Span.empty(),
        ident: az.pool.makeIdent(Span.empty(), "init")?,
        params: az.pool.pushIdList(params.asSlice())?,
        return_type: void_ty,
        body: BlockStmt{ span: Span.empty(), body: az.pool.pushIdList(stmts.asSlice())? },
        is_pub: true,
    });
}

fn macroCallStackContains(az: *Analyzer, macro_name: []const u8, target_name: []const u8): bool {
    let i: usize = 0;
    while (i < az.macro_call_stack.len) : (i += 1) {
        const e = az.macro_call_stack.items[i];
        if (std.mem.eql(u8, az.ty_pool.strSlice(e.macro_name), macro_name)
            && std.mem.eql(u8, az.ty_pool.strSlice(e.target_name), target_name))
        {
            return true;
        }
    }
    return false;
}

// ============================================================================
// Top-Level Module Macro Expansion Entry Point (`expandMacros`)
// ============================================================================

pub fn expandMacros(az: *Analyzer, mod: *Module): RaiiColError!bool {
    let i: usize = 0;
    while (i < (mod.body.len as usize)) : (i += 1) {
        const mod_item_id = idAt(az.pool, mod.body, i);
        switch (az.pool.getItem(mod_item_id)) {
            .Decl => |did| {
                switch (az.pool.getDecl(did)) {
                    .Class => |cid| {
                        const cls = az.pool.getClass(cid);
                        const cname = az.pool.identText(az.source, cls.ident);
                        let derived = ManagedVec<FuncId>.init(az.alloc);
                        let mi: usize = 0;
                        while (mi < (cls.meta.len as usize)) : (mi += 1) {
                            const mitem = az.pool.getMetaItem(idAt(az.pool, cls.meta, mi));
                            const mname = az.pool.identText(az.source, mitem.name);
                            if (!az.macro_defs.contains(mname)) continue;

                            if (macroCallStackContains(az, mname, cname)) {
                                let msg = OwnedBytes.init(az.alloc);
                                msg.appendFmt("Macro cycle detected: '@{s}' recursively invoked on class '{s}'", .{ mname, cname })?;
                                emitMetaError(az, msg.asSlice(), mitem.span, "break the recursive macro cycle.")?;
                                return false;
                            }
                            if (az.macro_call_stack.len >= 128) {
                                let msg = OwnedBytes.init(az.alloc);
                                msg.appendFmt("Macro recursion limit (128) exceeded in '@{s}'", .{mname})?;
                                emitMetaError(az, msg.asSlice(), mitem.span, "reduce macro nesting depth below 128.")?;
                                return false;
                            }

                            az.macro_call_stack.push(MacroCallEntry{
                                macro_name: az.ty_pool.internStr(mname)?,
                                target_name: az.ty_pool.internStr(cname)?,
                            })?;
                            let batch = ManagedVec<FuncId>.init(az.alloc);
                            expandSingleClassMacro(az, mname, cls, mitem, &batch)?;
                            * = az.macro_call_stack.pop();

                            let bi: usize = 0;
                            while (bi < batch.len) : (bi += 1) {
                                const df = az.pool.getFunc(batch.items[bi]);
                                if (df.meta.len > 0) {
                                    let msg = OwnedBytes.init(az.alloc);
                                    msg.appendFmt("Macro hygiene violation: generated code from '@{s}' cannot carry macro annotations", .{mname})?;
                                    emitMetaError(az, msg.asSlice(), mitem.span, "remove macro attributes from generated methods.")?;
                                    return false;
                                }
                                derived.push(batch.items[bi])?;
                            }
                        }

                        // Merge existing methods + derived methods + optional auto memberwise init
                        let merged = ManagedVec<u32>.init(az.alloc);

                        const needs_init = !cls.is_static
                            && !cls.is_union
                            && !hasMetaName(az.pool, az.source, cls.meta, "root")
                            && !hasMetaName(az.pool, az.source, cls.meta, "value")
                            && !hasMetaName(az.pool, az.source, cls.meta, "packed")
                            && !hasMetaName(az.pool, az.source, cls.meta, "extern")
                            && cls.generic_params.len == 0
                            && cls.fields.len > 0
                            && !hasMethodNamed(az.pool, az.source, cls.methods, "init");

                        if (needs_init) {
                            merged.push(generateMemberwiseInit(az, cls)?)?;
                        }
                        merged.appendSlice(az.pool.getIdSlice(cls.methods))?;

                        let di: usize = 0;
                        while (di < derived.len) : (di += 1) {
                            const df = az.pool.getFunc(derived.items[di]);
                            const dname = az.pool.identText(az.source, df.ident);
                            if (!hasMethodNamed(az.pool, az.source, cls.methods, dname)) {
                                merged.push(derived.items[di])?;
                            }
                        }

                        if (needs_init || derived.len > 0) {
                            az.pool.classes.items[cid as usize].methods = az.pool.pushIdList(merged.asSlice())?;
                            * = az.registerClassFromAst(cid)?;
                        }
                    },
                    .Enum => |eid| {
                        const en = az.pool.getEnum(eid);
                        const ename = az.pool.identText(az.source, en.ident);
                        let derived = ManagedVec<FuncId>.init(az.alloc);
                        let mi: usize = 0;
                        while (mi < (en.meta.len as usize)) : (mi += 1) {
                            const mitem = az.pool.getMetaItem(idAt(az.pool, en.meta, mi));
                            const mname = az.pool.identText(az.source, mitem.name);
                            if (!az.macro_defs.contains(mname)) continue;

                            if (macroCallStackContains(az, mname, ename)) {
                                let msg = OwnedBytes.init(az.alloc);
                                msg.appendFmt("Macro cycle detected: '@{s}' recursively invoked on enum '{s}'", .{ mname, ename })?;
                                emitMetaError(az, msg.asSlice(), mitem.span, "break the recursive macro cycle.")?;
                                return false;
                            }
                            if (az.macro_call_stack.len >= 128) {
                                let msg = OwnedBytes.init(az.alloc);
                                msg.appendFmt("Macro recursion limit (128) exceeded in '@{s}'", .{mname})?;
                                emitMetaError(az, msg.asSlice(), mitem.span, "reduce macro nesting depth below 128.")?;
                                return false;
                            }

                            az.macro_call_stack.push(MacroCallEntry{
                                macro_name: az.ty_pool.internStr(mname)?,
                                target_name: az.ty_pool.internStr(ename)?,
                            })?;
                            let batch = ManagedVec<FuncId>.init(az.alloc);
                            expandSingleEnumMacro(az, mname, en, &batch)?;
                            * = az.macro_call_stack.pop();

                            let bi: usize = 0;
                            while (bi < batch.len) : (bi += 1) {
                                const df = az.pool.getFunc(batch.items[bi]);
                                if (df.meta.len > 0) {
                                    let msg = OwnedBytes.init(az.alloc);
                                    msg.appendFmt("Macro hygiene violation: generated code from '@{s}' cannot carry macro annotations", .{mname})?;
                                    emitMetaError(az, msg.asSlice(), mitem.span, "remove macro attributes from generated methods.")?;
                                    return false;
                                }
                                derived.push(batch.items[bi])?;
                            }
                        }

                        if (derived.len > 0) {
                            let merged = ManagedVec<u32>.init(az.alloc);
                            merged.appendSlice(az.pool.getIdSlice(en.methods))?;
                            let di: usize = 0;
                            while (di < derived.len) : (di += 1) {
                                const df = az.pool.getFunc(derived.items[di]);
                                const dname = az.pool.identText(az.source, df.ident);
                                if (!hasMethodNamed(az.pool, az.source, en.methods, dname)) {
                                    merged.push(derived.items[di])?;
                                }
                            }
                            az.pool.enums.items[eid as usize].methods = az.pool.pushIdList(merged.asSlice())?;
                            * = az.registerEnumFromAst(eid)?;
                        }
                    },
                    else => {},
                }
            },
            else => {},
        }
    }
    return true;
}
