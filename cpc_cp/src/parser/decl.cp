// cpc_cp/src/parser/decl.cp
// Module-level parser, error-recovering driver, imports/exports, `@if` / `@c` blocks,
// and top-level declaration dispatch.
// Source parity: cpc/src/parser/decl.rs + mod.rs (parse_module / parse_module_with_recovery).

import std from "std";
import { OwnedBytes, ManagedVec, RaiiColError } from "cap:col";
import { Span, NO_NODE } from "../span.cp";
import { Token, TokenKind } from "../token.cp";
import { tokenize } from "../lexer.cp";
import { checkSourceSizeWith } from "../limits.cp";
import {
    StrRef, IdRange, Ident,
    Module, ModuleItem, ModuleItemId,
    ImportStmt, ImportStmtId, ImportSpecifier,
    ExportStmt, ExportStmtId, ExportSpecifier,
    Decl, DeclId, FuncId, VarDeclId,
    CfgIfDecl, CIncludeDecl, TypeAliasDecl,
    MetaItem, MetaArg, Stmt, VarDeclKind, Pattern, Expr, Lit
} from "../ast.cp";
import { Parser, ParseError } from "./state.cp";
import { parseType } from "./types.cp";
import { parseStmt, parseVarDecl } from "./stmt.cp";
import { parseExpr } from "./expr.cp";
import {
    parseClassOrStruct, parseTraitDecl, parseImplDecl,
    parseInterfaceDecl, parseEnumDecl, parseErrorSetDecl
} from "./container.cp";
import {
    parseMetaArg, parseMetaItemsImpl, parseMetaDef, parseDecDef,
    parseMacroDef, parseFuzzDecl, parseFunctionImpl, parseParamsImpl
} from "./decl_fn.cp";
import {
    trimSlice, poolifySubTokens, parseFnTypeSig
} from "./primary_util.cp";

// ============================================================================
// Required Re-Exported Contract Functions
// ============================================================================

pub fn parseMetaItems(p: *Parser): ParseError!IdRange {
    return parseMetaItemsImpl(p);
}

pub fn parseFunction(
    p: *Parser,
    is_pub: bool,
    is_async: bool,
    is_static: bool,
    is_unsafe: bool,
    meta_range: IdRange,
    start_span: Span,
): ParseError!FuncId {
    return parseFunctionImpl(p, is_pub, is_async, is_static, is_unsafe, meta_range, start_span);
}

pub fn parseParams(p: *Parser): ParseError!IdRange {
    return parseParamsImpl(p);
}

// ============================================================================
// Module Entry Points (`parseModule`, `parseModuleWithRecovery`)
// ============================================================================

pub fn parseModuleWithRecovery(p: *Parser): RaiiColError!Module {
    const size_ok = checkSourceSizeWith(p.limits, p.diags, p.source.len)?;
    if (!size_ok) {
        return Module.empty();
    }
    let items = ManagedVec<u32>.init(p.alloc);
    const start = p.peekSpan().start;
    while (!p.isAtEnd()) {
        const start_pos = p.pos;
        const diags_before = p.diags.count();
        const res = parseModuleItem(p, &items) catch (e) {
            if (e == ParseError.OutOfMemory) return RaiiColError.OutOfMemory;
            if (e == ParseError.LimitExceeded) break;
            if (p.diags.count() == diags_before) {
                if (e == ParseError.EndOfInput) {
                    p.emitEndOfInput() catch return RaiiColError.OutOfMemory;
                } else {
                    p.emitGeneric("syntax error in module item", p.peekSpan()) catch return RaiiColError.OutOfMemory;
                }
            }
            p.recoverModuleItem();
            if (!p.isAtEnd() and p.pos == start_pos) {
                p.pos += 1;
            }
            continue;
        };
        * = res;
    }
    const end = p.peekSpan().end;
    const body = p.pool.pushIdList(items.asSlice())?;
    return Module{ span: Span.new(start, end), body: body };
}

pub fn parseModule(p: *Parser): ParseError!Module {
    const mod = parseModuleWithRecovery(p) catch return ParseError.OutOfMemory;
    if (p.diags.hasErrors()) {
        return ParseError.SyntaxError;
    }
    return mod;
}

// ============================================================================
// Helpers for `parseModuleItem` & `parseDecl`
// ============================================================================

fn isDeclKeyword(p: *Parser): bool {
    const k = p.peekKind();
    if (k == TokenKind.Ident) {
        const t = p.tokenText(p.peek());
        return std.mem.eql(u8, t, "extern") or std.mem.eql(u8, t, "inline") or std.mem.eql(u8, t, "noinline");
    }
    return match (k) {
        TokenKind.Export, TokenKind.Pub, TokenKind.Const, TokenKind.Let,
        TokenKind.Var, TokenKind.ThreadLocal, TokenKind.Fn, TokenKind.Async,
        TokenKind.Static, TokenKind.Unsafe, TokenKind.Class, TokenKind.Struct,
        TokenKind.Union, TokenKind.Ref, TokenKind.Meta, TokenKind.Dec,
        TokenKind.Macro, TokenKind.Trait, TokenKind.Impl, TokenKind.Enum,
        TokenKind.Interface, TokenKind.ErrorKw, TokenKind.TypeKw => true,
        else => false,
    };
}

fn metaRangeContains(p: *Parser, range: IdRange, name: []const u8): bool {
    const ids = p.pool.getIdSlice(range);
    let i: usize = 0;
    while (i < ids.len) : (i += 1) {
        const m = p.pool.getMetaItem(ids[i]);
        if (std.mem.eql(u8, p.pool.identText(p.source, m.name), name)) return true;
    }
    return false;
}

fn appendMetaRanges(p: *Parser, a: IdRange, b: IdRange): ParseError!IdRange {
    if (b.len == 0) return a;
    if (a.len == 0) return b;
    let combined = ManagedVec<u32>.init(p.alloc);
    combined.appendSlice(p.pool.getIdSlice(a)) catch return ParseError.OutOfMemory;
    combined.appendSlice(p.pool.getIdSlice(b)) catch return ParseError.OutOfMemory;
    return p.pool.pushIdList(combined.asSlice()) catch return ParseError.OutOfMemory;
}

fn appendSingleMeta(p: *Parser, base: IdRange, item: MetaItem): ParseError!IdRange {
    const mid = p.pool.pushMetaItem(item) catch return ParseError.OutOfMemory;
    let combined = ManagedVec<u32>.init(p.alloc);
    combined.appendSlice(p.pool.getIdSlice(base)) catch return ParseError.OutOfMemory;
    combined.push(mid) catch return ParseError.OutOfMemory;
    return p.pool.pushIdList(combined.asSlice()) catch return ParseError.OutOfMemory;
}

fn pushDeclItem(p: *Parser, out_items: *ManagedVec<ModuleItemId>, decl: Decl): ParseError!void {
    const did = p.pool.pushDecl(decl) catch return ParseError.OutOfMemory;
    const mid = p.pool.pushItem(ModuleItem{ Decl: did }) catch return ParseError.OutOfMemory;
    out_items.push(mid) catch return ParseError.OutOfMemory;
}

fn pushStmtItem(p: *Parser, out_items: *ManagedVec<ModuleItemId>, st: Stmt): ParseError!void {
    const sid = p.pool.pushStmt(st) catch return ParseError.OutOfMemory;
    const mid = p.pool.pushItem(ModuleItem{ Stmt: sid }) catch return ParseError.OutOfMemory;
    out_items.push(mid) catch return ParseError.OutOfMemory;
}

fn callVarDecl(p: *Parser, is_pub: bool): ParseError!VarDeclId {
    const sp = p.peekSpan();
    const is_const = p.check(TokenKind.Const);
    const is_tl = p.check(TokenKind.ThreadLocal);
    const is_var = p.check(TokenKind.Var);
    return parseVarDecl(p, is_const, is_pub, is_tl, is_var, sp);
}

// ============================================================================
// `@if` & `@c { ... }` Top-Level Blocks
// ============================================================================

fn parseCfgIfBlock(p: *Parser, out_items: *ManagedVec<ModuleItemId>): ParseError!void {
    const start = (p.bump()?).span.start;
    * = p.bump()?;
    let cond: u32 = NO_NODE;
    if (p.check(TokenKind.LParen)) {
        * = p.bump()?;
        cond = parseExpr(p)?;
        * = p.expect(TokenKind.RParen)?;
    } else {
        cond = parseExpr(p)?;
    }
    * = p.expect(TokenKind.LBrace)?;
    let then_items = ManagedVec<u32>.init(p.alloc);
    while (!p.check(TokenKind.RBrace) and !p.isAtEnd()) {
        parseModuleItem(p, &then_items)?;
    }
    let end = (p.expect(TokenKind.RBrace)?).end;
    let else_items = ManagedVec<u32>.init(p.alloc);
    if (p.check(TokenKind.Else)) {
        * = p.bump()?;
        if (p.check(TokenKind.LBrace)) {
            * = p.bump()?;
            while (!p.check(TokenKind.RBrace) and !p.isAtEnd()) {
                parseModuleItem(p, &else_items)?;
            }
            end = (p.expect(TokenKind.RBrace)?).end;
        } else if (p.check(TokenKind.At) or p.check(TokenKind.If)) {
            parseModuleItem(p, &else_items)?;
            end = p.peekSpan().start;
        }
    }
    const trange = p.pool.pushIdList(then_items.asSlice()) catch return ParseError.OutOfMemory;
    const erange = p.pool.pushIdList(else_items.asSlice()) catch return ParseError.OutOfMemory;
    const cid = p.pool.pushCfgIf(CfgIfDecl{
        span: Span.new(start, end),
        cond: cond,
        then_items: trange,
        else_items: erange,
    }) catch return ParseError.OutOfMemory;
    pushDeclItem(p, out_items, Decl{ CfgIf: cid })?;
}

fn isCBlockAhead(p: *Parser): bool {
    const snap = p.save();
    p.suppress_errors = true;
    * = p.bump() catch {
        p.restore(snap);
        return false;
    };
    let ok = false;
    if (p.check(TokenKind.Ident) and std.mem.eql(u8, p.tokenText(p.peek()), "c")) {
        * = p.bump() catch {};
        if (p.check(TokenKind.LParen)) {
            * = p.bump() catch {};
            let depth: i32 = 1;
            while (depth > 0 and !p.isAtEnd()) {
                const tok = p.bump() catch break;
                if (tok.kind == TokenKind.LParen) depth += 1;
                else if (tok.kind == TokenKind.RParen) depth -= 1;
            }
        }
        ok = p.check(TokenKind.LBrace);
    }
    p.restore(snap);
    return ok;
}

fn parseCBlock(
    p: *Parser,
    is_pub: bool,
    is_export: bool,
    has_explicit_pub: bool,
    out_items: *ManagedVec<ModuleItemId>,
): ParseError!void {
    * = p.bump()?;
    const c_ident = p.parseIdent()?;
    let c_args = ManagedVec<u32>.init(p.alloc);
    if (p.check(TokenKind.LParen)) {
        * = p.bump()?;
        while (!p.check(TokenKind.RParen) and !p.isAtEnd()) {
            const aid = parseMetaArg(p)?;
            c_args.push(aid) catch return ParseError.OutOfMemory;
            if (p.check(TokenKind.Comma)) * = p.bump()?;
        }
        * = p.expect(TokenKind.RParen)?;
    }
    const c_args_range = p.pool.pushIdList(c_args.asSlice()) catch return ParseError.OutOfMemory;
    * = p.expect(TokenKind.LBrace)?;
    while (!p.check(TokenKind.RBrace) and !p.isAtEnd()) {
        const item_meta = parseMetaItemsImpl(p)?;
        let item_is_pub = is_pub;
        let item_is_export = is_export;
        let item_has_explicit_pub = has_explicit_pub;
        while (p.check(TokenKind.Export) or p.check(TokenKind.Pub) or p.check(TokenKind.Private)) {
            if (p.check(TokenKind.Export)) {
                item_is_pub = true;
                item_is_export = true;
            } else if (p.check(TokenKind.Pub)) {
                item_is_pub = true;
                item_has_explicit_pub = true;
            } else {
                item_is_pub = false;
                item_is_export = false;
                item_has_explicit_pub = false;
            }
            * = p.bump()?;
        }
        if (p.check(TokenKind.StringLiteral)) {
            const tok = p.bump()?;
            const header = p.internToken(tok)?;
            pushDeclItem(p, out_items, Decl{ CInclude: CIncludeDecl{ span: tok.span, header: header } })?;
            if (p.check(TokenKind.Comma) or p.check(TokenKind.Semicolon)) * = p.bump()?;
        } else if (p.check(TokenKind.TypeKw)) {
            const start_ta = (p.bump()?).span.start;
            const ident = p.parseIdent()?;
            * = p.expect(TokenKind.Assign)?;
            const target_ty = parseType(p)?;
            if (p.check(TokenKind.Semicolon)) * = p.bump()?;
            const end_ta = p.peekSpan().start;
            const taid = p.pool.pushTypeAlias(TypeAliasDecl{
                span: Span.new(start_ta, end_ta),
                ident: ident,
                target_ty: target_ty,
                is_pub: item_is_pub,
            }) catch return ParseError.OutOfMemory;
            pushDeclItem(p, out_items, Decl{ TypeAlias: taid })?;
        } else if (p.check(TokenKind.Struct) or p.check(TokenKind.Union) or p.check(TokenKind.Class)) {
            const sp = p.peekSpan();
            const cid = parseClassOrStruct(p, item_is_pub, false, false, false, IdRange.empty(), sp)?;
            let cls = p.pool.getClass(cid);
            cls.is_pub = item_is_pub;
            if (!metaRangeContains(p, cls.meta, "extern") and !metaRangeContains(p, cls.meta, "opaque")) {
                const esym = p.internSlice("extern")?;
                cls.meta = appendSingleMeta(p, cls.meta, MetaItem{
                    span: c_ident.span,
                    name: Ident.new(c_ident.span, esym),
                    args: IdRange.empty(),
                })?;
            }
            cls.meta = appendMetaRanges(p, cls.meta, item_meta)?;
            p.pool.classes.items[cid as usize] = cls;
            pushDeclItem(p, out_items, Decl{ Class: cid })?;
        } else if (p.check(TokenKind.Enum)) {
            const sp = p.peekSpan();
            const eid = parseEnumDecl(p, item_is_pub, item_meta, sp)?;
            pushDeclItem(p, out_items, Decl{ Enum: eid })?;
        } else if (p.check(TokenKind.Const) or p.check(TokenKind.Var) or p.check(TokenKind.Let)) {
            const vid = callVarDecl(p, item_is_pub)?;
            let v = p.pool.getVarDecl(vid);
            v.is_c = true;
            let init_is_undef = v.init_expr == NO_NODE;
            if (!init_is_undef) {
                const ie = p.pool.getExpr(v.init_expr);
                switch (ie) {
                    .Lit lit => {
                        switch (lit) {
                            .Undefined => { init_is_undef = true; },
                            else => {},
                        }
                    },
                    else => {},
                }
            }
            v.is_extern = init_is_undef;
            v.is_pub = item_is_pub;
            v.is_export = item_is_export;
            v.is_pub_export = item_has_explicit_pub and item_is_export;
            p.pool.var_decls.items[vid as usize] = v;
            pushStmtItem(p, out_items, Stmt{ Var: vid })?;
        } else if (p.check(TokenKind.Ident) and std.mem.eql(u8, p.tokenText(p.peek()), "extern") and (
            p.checkAt(1, TokenKind.Const) or p.checkAt(1, TokenKind.Var) or p.checkAt(1, TokenKind.Let) or p.checkAt(1, TokenKind.ThreadLocal)
        )) {
            * = p.bump()?;
            const vid = callVarDecl(p, item_is_pub)?;
            let v = p.pool.getVarDecl(vid);
            v.is_c = true;
            v.is_extern = true;
            v.is_pub = item_is_pub;
            v.is_export = item_is_export;
            v.is_pub_export = item_has_explicit_pub and item_is_export;
            p.pool.var_decls.items[vid as usize] = v;
            pushStmtItem(p, out_items, Stmt{ Var: vid })?;
        } else {
            const fspan = p.peekSpan();
            const fid = parseFunctionImpl(p, item_is_pub, false, false, false, item_meta, fspan)?;
            let f = p.pool.getFunc(fid);
            f.is_pub = item_is_pub;
            if (item_is_export and !metaRangeContains(p, f.meta, "export")) {
                const esym = p.internSlice("export")?;
                f.meta = appendSingleMeta(p, f.meta, MetaItem{
                    span: f.span,
                    name: Ident.new(f.span, esym),
                    args: IdRange.empty(),
                })?;
            }
            if (!metaRangeContains(p, f.meta, "c")) {
                const csym = p.internSlice("c")?;
                f.meta = appendSingleMeta(p, f.meta, MetaItem{
                    span: c_ident.span,
                    name: Ident.new(c_ident.span, csym),
                    args: c_args_range,
                })?;
            }
            p.pool.funcs.items[fid as usize] = f;
            pushDeclItem(p, out_items, Decl{ Func: fid })?;
        }
    }
    * = p.expect(TokenKind.RBrace)?;
}

// ============================================================================
// Module Item & Declaration Parsing
// ============================================================================

pub fn parseModuleItem(p: *Parser, out_items: *ManagedVec<ModuleItemId>): ParseError!void {
    let is_pub = false;
    let is_export = false;
    let has_explicit_pub = false;
    let has_pub_or_priv = false;
    while (p.check(TokenKind.Export) or p.check(TokenKind.Pub) or p.check(TokenKind.Private)) {
        has_pub_or_priv = true;
        if (p.check(TokenKind.Export)) {
            is_pub = true;
            is_export = true;
        } else if (p.check(TokenKind.Pub)) {
            is_pub = true;
            has_explicit_pub = true;
        } else {
            is_pub = false;
            is_export = false;
            has_explicit_pub = false;
        }
        * = p.bump()?;
    }
    if (is_pub) {
        if (p.check(TokenKind.LBrace)) {
            const eid = parseExportStmt(p)?;
            const mid = p.pool.pushItem(ModuleItem{ Export: eid }) catch return ParseError.OutOfMemory;
            out_items.push(mid) catch return ParseError.OutOfMemory;
            return;
        }
        if (p.check(TokenKind.Star)) {
            const eid = parseExportStarStmt(p)?;
            const mid = p.pool.pushItem(ModuleItem{ Export: eid }) catch return ParseError.OutOfMemory;
            out_items.push(mid) catch return ParseError.OutOfMemory;
            return;
        }
    }
    if (p.check(TokenKind.At)) {
        const nk = p.peekKindAt(1);
        const is_cfg_if = nk == TokenKind.If or (nk == TokenKind.Ident and std.mem.eql(u8, p.tokenText(p.peekAt(1)), "if"));
        if (is_cfg_if) {
            parseCfgIfBlock(p, out_items)?;
            return;
        }
        if (isCBlockAhead(p)) {
            parseCBlock(p, is_pub, is_export, has_explicit_pub, out_items)?;
            return;
        }
        // Lookahead past `@...` attributes to see if a variable or declaration follows
        const snap = p.save();
        p.suppress_errors = true;
        while (p.check(TokenKind.At)) {
            * = p.bump() catch break;
            if (p.check(TokenKind.LBracket)) {
                * = p.bump() catch break;
                let depth: i32 = 1;
                while (depth > 0 and !p.isAtEnd()) {
                    if (p.check(TokenKind.LBracket)) depth += 1;
                    else if (p.check(TokenKind.RBracket)) depth -= 1;
                    * = p.bump() catch break;
                }
            } else {
                * = p.bump() catch break;
                if (p.check(TokenKind.LParen)) {
                    * = p.bump() catch break;
                    let depth: i32 = 1;
                    while (depth > 0 and !p.isAtEnd()) {
                        if (p.check(TokenKind.LParen)) depth += 1;
                        else if (p.check(TokenKind.RParen)) depth -= 1;
                        * = p.bump() catch break;
                    }
                }
            }
        }
        while (p.check(TokenKind.Export) or p.check(TokenKind.Pub) or p.check(TokenKind.Private)) {
            * = p.bump() catch break;
        }
        let is_extern = false;
        if (p.check(TokenKind.Ident) and std.mem.eql(u8, p.tokenText(p.peek()), "extern")) {
            * = p.bump() catch {};
            is_extern = true;
        }
        const after_k = p.peekKind();
        const is_var_after = after_k == TokenKind.Let or after_k == TokenKind.Const or after_k == TokenKind.Var or after_k == TokenKind.ThreadLocal;
        const is_decl_after = isDeclKeyword(p) or is_extern;
        p.restore(snap);

        if (is_var_after) {
            const meta_list = parseMetaItemsImpl(p)?;
            while (p.check(TokenKind.Export) or p.check(TokenKind.Pub) or p.check(TokenKind.Private)) {
                has_pub_or_priv = true;
                if (p.check(TokenKind.Export)) {
                    is_pub = true;
                    is_export = true;
                } else if (p.check(TokenKind.Pub)) {
                    is_pub = true;
                    has_explicit_pub = true;
                } else {
                    is_pub = false;
                    is_export = false;
                    has_explicit_pub = false;
                }
                * = p.bump()?;
            }
            if (is_extern) * = p.bump()?;
            const is_tl = metaRangeContains(p, meta_list, "tls") or metaRangeContains(p, meta_list, "threadlocal");
            const is_c = metaRangeContains(p, meta_list, "c");
            const vid = callVarDecl(p, is_pub)?;
            let v = p.pool.getVarDecl(vid);
            if (has_pub_or_priv) {
                v.is_pub = is_pub;
                v.is_export = is_export;
                v.is_pub_export = has_explicit_pub and is_export;
            }
            if (is_tl) v.is_threadlocal = true;
            if (is_extern) {
                v.is_extern = true;
                v.is_c = true;
            } else if (is_c) {
                v.is_c = true;
            }
            p.pool.var_decls.items[vid as usize] = v;
            pushStmtItem(p, out_items, Stmt{ Var: vid })?;
            return;
        }
        if (is_decl_after) {
            const start_sp = p.peekSpan();
            const meta_list = parseMetaItemsImpl(p)?;
            const did = parseDeclInternal(p, is_pub, is_export, meta_list, start_sp)?;
            const mid = p.pool.pushItem(ModuleItem{ Decl: did }) catch return ParseError.OutOfMemory;
            out_items.push(mid) catch return ParseError.OutOfMemory;
            return;
        }
    }

    const k = p.peekKind();
    if (k == TokenKind.Import) {
        const iid = parseImportStmt(p)?;
        const mid = p.pool.pushItem(ModuleItem{ Import: iid }) catch return ParseError.OutOfMemory;
        out_items.push(mid) catch return ParseError.OutOfMemory;
        return;
    }
    if (k == TokenKind.ThreadLocal) {
        const vid = callVarDecl(p, is_pub)?;
        let v = p.pool.getVarDecl(vid);
        if (has_pub_or_priv) {
            v.is_pub = is_pub;
            v.is_export = is_export;
            v.is_pub_export = has_explicit_pub and is_export;
        }
        v.is_threadlocal = true;
        p.pool.var_decls.items[vid as usize] = v;
        pushStmtItem(p, out_items, Stmt{ Var: vid })?;
        return;
    }
    if (k == TokenKind.Let or k == TokenKind.Const or k == TokenKind.Var) {
        const vid = callVarDecl(p, is_pub)?;
        let v = p.pool.getVarDecl(vid);
        if (has_pub_or_priv) {
            v.is_pub = is_pub;
            v.is_export = is_export;
            v.is_pub_export = has_explicit_pub and is_export;
        }
        p.pool.var_decls.items[vid as usize] = v;
        if (v.kind == VarDeclKind.Const and v.ty == NO_NODE and v.pat != NO_NODE and v.init_expr != NO_NODE) {
            const pnode = p.pool.getPattern(v.pat);
            const enode = p.pool.getExpr(v.init_expr);
            switch (pnode) {
                .Ident id => {
                    switch (enode) {
                        .Zig z => {
                            const trimmed = trimSlice(p.pool.strSlice(p.source, z.code));
                            let fn_part = trimmed;
                            if (trimmed.len >= 6 and std.mem.eql(u8, trimmed[0..6], "*const")) {
                                fn_part = trimSlice(trimmed[6..]);
                            } else if (trimmed.len >= 1 and trimmed[0] == '*') {
                                fn_part = trimSlice(trimmed[1..]);
                            }
                            const is_fn_sig = (fn_part.len >= 3 and std.mem.eql(u8, fn_part[0..3], "fn ")) or
                                (fn_part.len >= 3 and std.mem.eql(u8, fn_part[0..3], "fn("));
                            if (is_fn_sig) {
                                let lex_out = tokenize(p.alloc, fn_part) catch return ParseError.OutOfMemory;
                                poolifySubTokens(fn_part, &lex_out)?;
                                let sub_p = Parser.init(
                                    p.alloc,
                                    fn_part,
                                    lex_out.tokens.asSlice(),
                                    lex_out.string_pool.asSlice(),
                                    p.pool,
                                    p.diags,
                                    p.limits,
                                );
                                sub_p.suppress_errors = true;
                                const ty_res = parseFnTypeSig(&sub_p, false) catch NO_NODE;
                                if (ty_res != NO_NODE and sub_p.isAtEnd()) {
                                    const taid = p.pool.pushTypeAlias(TypeAliasDecl{
                                        span: v.span,
                                        ident: id,
                                        target_ty: ty_res,
                                        is_pub: v.is_pub,
                                    }) catch return ParseError.OutOfMemory;
                                    pushDeclItem(p, out_items, Decl{ TypeAlias: taid })?;
                                    return;
                                }
                            }
                        },
                        else => {},
                    }
                },
                else => {},
            }
        }
        pushStmtItem(p, out_items, Stmt{ Var: vid })?;
        return;
    }
    const is_direct_decl = match (k) {
        TokenKind.Meta, TokenKind.Dec, TokenKind.Macro, TokenKind.Fn,
        TokenKind.Class, TokenKind.Struct, TokenKind.Union, TokenKind.Ref,
        TokenKind.Interface, TokenKind.ErrorKw, TokenKind.Trait, TokenKind.Impl,
        TokenKind.Enum, TokenKind.Async, TokenKind.Static, TokenKind.Fuzz,
        TokenKind.TypeKw => true,
        else => false,
    };
    if (is_direct_decl) {
        const sp = p.peekSpan();
        const did = parseDeclInternal(p, is_pub, is_export, IdRange.empty(), sp)?;
        const mid = p.pool.pushItem(ModuleItem{ Decl: did }) catch return ParseError.OutOfMemory;
        out_items.push(mid) catch return ParseError.OutOfMemory;
        return;
    }
    if (k == TokenKind.Ident) {
        const t = p.tokenText(p.peek());
        if (std.mem.eql(u8, t, "extern") or std.mem.eql(u8, t, "inline") or std.mem.eql(u8, t, "noinline")) {
            if (std.mem.eql(u8, t, "extern") and (
                p.checkAt(1, TokenKind.Const) or p.checkAt(1, TokenKind.Var) or p.checkAt(1, TokenKind.Let) or p.checkAt(1, TokenKind.ThreadLocal)
            )) {
                * = p.bump()?;
                const vid = callVarDecl(p, is_pub)?;
                let v = p.pool.getVarDecl(vid);
                v.is_extern = true;
                v.is_c = true;
                if (has_pub_or_priv) {
                    v.is_pub = is_pub;
                    v.is_export = is_export;
                    v.is_pub_export = has_explicit_pub and is_export;
                }
                p.pool.var_decls.items[vid as usize] = v;
                pushStmtItem(p, out_items, Stmt{ Var: vid })?;
                return;
            }
            const sp = p.peekSpan();
            const did = parseDeclInternal(p, is_pub, is_export, IdRange.empty(), sp)?;
            const mid = p.pool.pushItem(ModuleItem{ Decl: did }) catch return ParseError.OutOfMemory;
            out_items.push(mid) catch return ParseError.OutOfMemory;
            return;
        }
    }
    if (k == TokenKind.Unsafe) {
        if (p.checkAt(1, TokenKind.LBrace)) {
            const sid = parseStmt(p)?;
            const mid = p.pool.pushItem(ModuleItem{ Stmt: sid }) catch return ParseError.OutOfMemory;
            out_items.push(mid) catch return ParseError.OutOfMemory;
            return;
        }
        const sp = p.peekSpan();
        const did = parseDeclInternal(p, is_pub, is_export, IdRange.empty(), sp)?;
        const mid = p.pool.pushItem(ModuleItem{ Decl: did }) catch return ParseError.OutOfMemory;
        out_items.push(mid) catch return ParseError.OutOfMemory;
        return;
    }
    const sid = parseStmt(p)?;
    const mid = p.pool.pushItem(ModuleItem{ Stmt: sid }) catch return ParseError.OutOfMemory;
    out_items.push(mid) catch return ParseError.OutOfMemory;
}

pub fn parseDecl(p: *Parser, is_pub: bool, meta_range: IdRange, start_span: Span): ParseError!DeclId {
    return parseDeclInternal(p, is_pub, false, meta_range, start_span);
}

fn parseDeclInternal(
    p: *Parser,
    is_pub_in: bool,
    is_export_in: bool,
    meta_range: IdRange,
    start_span: Span,
): ParseError!DeclId {
    let is_pub = is_pub_in;
    let is_export = is_export_in;
    while (p.check(TokenKind.Export) or p.check(TokenKind.Pub) or p.check(TokenKind.Private)) {
        if (p.check(TokenKind.Export)) {
            is_pub = true;
            is_export = true;
        } else if (p.check(TokenKind.Pub)) {
            is_pub = true;
        } else {
            is_pub = false;
            is_export = false;
        }
        * = p.bump()?;
    }
    const k = p.peekKind();
    if (k == TokenKind.Meta) {
        const id = parseMetaDef(p, meta_range)?;
        return p.pool.pushDecl(Decl{ Meta: id }) catch return ParseError.OutOfMemory;
    }
    if (k == TokenKind.Dec) {
        const id = parseDecDef(p, meta_range)?;
        return p.pool.pushDecl(Decl{ Dec: id }) catch return ParseError.OutOfMemory;
    }
    if (k == TokenKind.Macro) {
        const id = parseMacroDef(p, meta_range)?;
        return p.pool.pushDecl(Decl{ Macro: id }) catch return ParseError.OutOfMemory;
    }
    if (k == TokenKind.Fuzz) {
        const id = parseFuzzDecl(p)?;
        return p.pool.pushDecl(Decl{ Fuzz: id }) catch return ParseError.OutOfMemory;
    }
    if (k == TokenKind.Static) {
        const nk = p.peekKindAt(1);
        if (nk == TokenKind.Class or nk == TokenKind.Struct or nk == TokenKind.Ref) {
            const cid = parseClassOrStruct(p, is_pub, false, false, false, meta_range, start_span)?;
            return p.pool.pushDecl(Decl{ Class: cid }) catch return ParseError.OutOfMemory;
        }
        const fid = parseFunctionImpl(p, is_pub, false, false, false, meta_range, start_span)?;
        if (is_export) {
            let f = p.pool.getFunc(fid);
            if (!metaRangeContains(p, f.meta, "export")) {
                const esym = p.internSlice("export")?;
                f.meta = appendSingleMeta(p, f.meta, MetaItem{
                    span: f.span,
                    name: Ident.new(f.span, esym),
                    args: IdRange.empty(),
                })?;
                p.pool.funcs.items[fid as usize] = f;
            }
        }
        return p.pool.pushDecl(Decl{ Func: fid }) catch return ParseError.OutOfMemory;
    }
    if (k == TokenKind.Fn or k == TokenKind.Async or k == TokenKind.Unsafe or (
        k == TokenKind.Ident and (
            std.mem.eql(u8, p.tokenText(p.peek()), "extern") or
            std.mem.eql(u8, p.tokenText(p.peek()), "inline") or
            std.mem.eql(u8, p.tokenText(p.peek()), "noinline")
        )
    )) {
        const fid = parseFunctionImpl(p, is_pub, false, false, false, meta_range, start_span)?;
        if (is_export) {
            let f = p.pool.getFunc(fid);
            if (!metaRangeContains(p, f.meta, "export")) {
                const esym = p.internSlice("export")?;
                f.meta = appendSingleMeta(p, f.meta, MetaItem{
                    span: f.span,
                    name: Ident.new(f.span, esym),
                    args: IdRange.empty(),
                })?;
                p.pool.funcs.items[fid as usize] = f;
            }
        }
        return p.pool.pushDecl(Decl{ Func: fid }) catch return ParseError.OutOfMemory;
    }
    if (k == TokenKind.Class or k == TokenKind.Struct or k == TokenKind.Union or k == TokenKind.Ref) {
        const cid = parseClassOrStruct(p, is_pub, false, false, false, meta_range, start_span)?;
        return p.pool.pushDecl(Decl{ Class: cid }) catch return ParseError.OutOfMemory;
    }
    if (k == TokenKind.Trait) {
        const tid = parseTraitDecl(p, is_pub, start_span)?;
        p.pool.traits.items[tid as usize].meta = meta_range;
        return p.pool.pushDecl(Decl{ Trait: tid }) catch return ParseError.OutOfMemory;
    }
    if (k == TokenKind.Impl) {
        const iid = parseImplDecl(p, start_span)?;
        p.pool.impls.items[iid as usize].meta = meta_range;
        return p.pool.pushDecl(Decl{ Impl: iid }) catch return ParseError.OutOfMemory;
    }
    if (k == TokenKind.Interface) {
        const iid = parseInterfaceDecl(p, is_pub, start_span)?;
        return p.pool.pushDecl(Decl{ Interface: iid }) catch return ParseError.OutOfMemory;
    }
    if (k == TokenKind.Enum) {
        const eid = parseEnumDecl(p, is_pub, meta_range, start_span)?;
        return p.pool.pushDecl(Decl{ Enum: eid }) catch return ParseError.OutOfMemory;
    }
    if (k == TokenKind.ErrorKw) {
        const eid = parseErrorSetDecl(p, start_span)?;
        return p.pool.pushDecl(Decl{ ErrorSet: eid }) catch return ParseError.OutOfMemory;
    }
    if (k == TokenKind.TypeKw) {
        const start = (p.bump()?).span.start;
        const ident = p.parseIdent()?;
        * = p.expect(TokenKind.Assign)?;
        const target_ty = parseType(p)?;
        if (p.check(TokenKind.Semicolon)) * = p.bump()?;
        const end = p.peekSpan().start;
        const taid = p.pool.pushTypeAlias(TypeAliasDecl{
            span: Span.new(start, end),
            ident: ident,
            target_ty: target_ty,
            is_pub: is_pub,
        }) catch return ParseError.OutOfMemory;
        return p.pool.pushDecl(Decl{ TypeAlias: taid }) catch return ParseError.OutOfMemory;
    }
    const bad = p.bump()?;
    p.emitUnexpected(bad.kind, bad.span)?;
    return ParseError.SyntaxError;
}

// ============================================================================
// Import & Export Statements
// ============================================================================

pub fn parseImportStmt(p: *Parser): ParseError!ImportStmtId {
    const start = (p.expect(TokenKind.Import)?).start;
    let specifiers = ManagedVec<u32>.init(p.alloc);
    let default_specifier: Ident? = null;
    if (p.check(TokenKind.StringLiteral)) {
        const stok = p.bump()?;
        const src = p.internToken(stok)?;
        let end = stok.span.end;
        if (p.check(TokenKind.Semicolon)) end = (p.bump()?).span.end;
        return p.pool.pushImport(ImportStmt{
            span: Span.new(start, end),
            specifiers: IdRange.empty(),
            default_specifier: null,
            source: src,
        }) catch return ParseError.OutOfMemory;
    }
    if (p.check(TokenKind.LBrace)) {
        * = p.bump()?;
        while (!p.check(TokenKind.RBrace) and !p.isAtEnd()) {
            const nk = p.peekKindAt(1);
            if (p.check(TokenKind.TypeKw) and nk != TokenKind.As and nk != TokenKind.Comma and nk != TokenKind.RBrace and nk != TokenKind.Eof) {
                * = p.bump()?;
            }
            const imported = p.parseMemberIdent()?;
            let local = imported;
            if (p.check(TokenKind.As)) {
                * = p.bump()?;
                local = p.parseIdent()?;
            }
            const sid = p.pool.pushImportSpec(ImportSpecifier{ imported: imported, local: local }) catch return ParseError.OutOfMemory;
            specifiers.push(sid) catch return ParseError.OutOfMemory;
            if (p.check(TokenKind.Comma)) * = p.bump()?;
        }
        * = p.expect(TokenKind.RBrace)?;
    } else if (p.check(TokenKind.Star)) {
        * = p.bump()?;
        * = p.expect(TokenKind.As)?;
        default_specifier = p.parseIdent()?;
    } else if (p.check(TokenKind.Ident)) {
        default_specifier = p.parseIdent()?;
        if (p.check(TokenKind.Comma)) {
            * = p.bump()?;
            if (p.check(TokenKind.LBrace)) {
                * = p.bump()?;
                while (!p.check(TokenKind.RBrace) and !p.isAtEnd()) {
                    const nk = p.peekKindAt(1);
                    if (p.check(TokenKind.TypeKw) and nk != TokenKind.As and nk != TokenKind.Comma and nk != TokenKind.RBrace and nk != TokenKind.Eof) {
                        * = p.bump()?;
                    }
                    const imported = p.parseMemberIdent()?;
                    let local = imported;
                    if (p.check(TokenKind.As)) {
                        * = p.bump()?;
                        local = p.parseIdent()?;
                    }
                    const sid = p.pool.pushImportSpec(ImportSpecifier{ imported: imported, local: local }) catch return ParseError.OutOfMemory;
                    specifiers.push(sid) catch return ParseError.OutOfMemory;
                    if (p.check(TokenKind.Comma)) * = p.bump()?;
                }
                * = p.expect(TokenKind.RBrace)?;
            }
        }
    }
    * = p.expect(TokenKind.From)?;
    const stok = p.bump()?;
    if (stok.kind != TokenKind.StringLiteral) {
        p.emitExpected(TokenKind.StringLiteral, stok.kind, stok.span)?;
        return ParseError.SyntaxError;
    }
    const source = p.internToken(stok)?;
    if (p.check(TokenKind.Semicolon)) * = p.bump()?;
    const srange = p.pool.pushIdList(specifiers.asSlice()) catch return ParseError.OutOfMemory;
    return p.pool.pushImport(ImportStmt{
        span: Span.new(start, stok.span.end),
        specifiers: srange,
        default_specifier: default_specifier,
        source: source,
    }) catch return ParseError.OutOfMemory;
}

pub fn parseExportStmt(p: *Parser): ParseError!ExportStmtId {
    const start = (p.expect(TokenKind.LBrace)?).start;
    let specifiers = ManagedVec<u32>.init(p.alloc);
    while (!p.check(TokenKind.RBrace) and !p.isAtEnd()) {
        const nk = p.peekKindAt(1);
        if (p.check(TokenKind.TypeKw) and nk != TokenKind.As and nk != TokenKind.Comma and nk != TokenKind.RBrace and nk != TokenKind.Eof) {
            * = p.bump()?;
        }
        const local = p.parseMemberIdent()?;
        let exported = local;
        if (p.check(TokenKind.As)) {
            * = p.bump()?;
            exported = p.parseMemberIdent()?;
        }
        const sid = p.pool.pushExportSpec(ExportSpecifier{ local: local, exported: exported }) catch return ParseError.OutOfMemory;
        specifiers.push(sid) catch return ParseError.OutOfMemory;
        if (p.check(TokenKind.Comma)) * = p.bump()?;
    }
    let end = (p.expect(TokenKind.RBrace)?).end;
    let source: StrRef? = null;
    if (p.check(TokenKind.From)) {
        * = p.bump()?;
        const stok = p.bump()?;
        if (stok.kind != TokenKind.StringLiteral) {
            p.emitExpected(TokenKind.StringLiteral, stok.kind, stok.span)?;
            return ParseError.SyntaxError;
        }
        source = p.internToken(stok)?;
        end = stok.span.end;
    }
    if (p.check(TokenKind.Semicolon)) end = (p.bump()?).span.end;
    const srange = p.pool.pushIdList(specifiers.asSlice()) catch return ParseError.OutOfMemory;
    return p.pool.pushExport(ExportStmt{
        span: Span.new(start, end),
        specifiers: srange,
        source: source,
    }) catch return ParseError.OutOfMemory;
}

pub fn parseExportStarStmt(p: *Parser): ParseError!ExportStmtId {
    const start = (p.expect(TokenKind.Star)?).start;
    * = p.expect(TokenKind.From)?;
    const stok = p.bump()?;
    if (stok.kind != TokenKind.StringLiteral) {
        p.emitExpected(TokenKind.StringLiteral, stok.kind, stok.span)?;
        return ParseError.SyntaxError;
    }
    const source = p.internToken(stok)?;
    let end = stok.span.end;
    if (p.check(TokenKind.Semicolon)) end = (p.bump()?).span.end;
    return p.pool.pushExport(ExportStmt{
        span: Span.new(start, end),
        specifiers: IdRange.empty(),
        source: source,
    }) catch return ParseError.OutOfMemory;
}
