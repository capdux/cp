// cpc_cp/src/parser/decl_fn.cp
// Function, parameter, metadata attribute, macro/dec/meta/fuzz declarations,
// Zig function qualifiers, and AST receiver/mutation/deref analysis helpers.
// Source parity: cpc/src/parser/decl.rs (lines 1-310 & 1100-2029).

import std from "std";
import { OwnedBytes, ManagedVec } from "cap:col";
import { Span, NO_NODE } from "../span.cp";
import { Token, TokenKind } from "../token.cp";
import {
    StrRef, IdRange, Ident,
    FuncId, MetaDefId, DecDefId, MacroDefId, FuzzDeclId,
    TypeId, ExprId, StmtId,
    Function, Param, MetaItem, MetaArg, NamedMetaArg,
    MetaDef, MetaParam, DecDef, MacroDef, FuzzDecl,
    BlockStmt, Stmt, Expr, BinaryOp,
    TypeNode, ResultTypeNode, BorrowTypeNode
} from "../ast.cp";
import { Parser, ParseError } from "./state.cp";
import { parseType, parseGenericParams } from "./types.cp";
import { parseBlock, parseStmt } from "./stmt.cp";
import { parsePrimary } from "./primary.cp";
import { parseExpr } from "./expr.cp";
import {
    isTypeStartKind, typeToStr, isErrorTypeRhsStart, parseErrorTypeRhs
} from "./primary_util.cp";

// ============================================================================
// Metadata Attributes (`@meta(...)`, `@[a, b]`)
// ============================================================================

fn isMetaIdentKind(k: TokenKind): bool {
    return match (k) {
        TokenKind.Ident, TokenKind.Class, TokenKind.Struct, TokenKind.Fn,
        TokenKind.Auto, TokenKind.Ref, TokenKind.Let, TokenKind.Const,
        TokenKind.Meta, TokenKind.Dec, TokenKind.Macro, TokenKind.Async,
        TokenKind.Static, TokenKind.Mut, TokenKind.Move, TokenKind.Own,
        TokenKind.Import, TokenKind.Export, TokenKind.Pub, TokenKind.TypeKw,
        TokenKind.CStr, TokenKind.As, TokenKind.From, TokenKind.Unsafe,
        TokenKind.Arena => true,
        else => false,
    };
}

pub fn parseMetaIdent(p: *Parser): ParseError!Ident {
    if (p.isAtEnd()) {
        p.emitEndOfInput()?;
        return ParseError.EndOfInput;
    }
    const tok = p.bump()?;
    if (isMetaIdentKind(tok.kind)) {
        const sym = p.internToken(tok)?;
        return Ident.new(tok.span, sym);
    }
    p.emitExpected(TokenKind.Ident, tok.kind, tok.span)?;
    return ParseError.SyntaxError;
}

pub fn parseMetaArg(p: *Parser): ParseError!u32 {
    if (isMetaIdentKind(p.peekKind()) and !p.check(TokenKind.Auto) and p.checkAt(1, TokenKind.Colon)) {
        const id = parseMetaIdent(p)?;
        * = p.bump()?;
        const expr = parseExpr(p)?;
        return p.pool.pushMetaArg(MetaArg{
            Named: NamedMetaArg{ name: id, val: expr },
        }) catch return ParseError.OutOfMemory;
    }
    const expr = parseExpr(p)?;
    return p.pool.pushMetaArg(MetaArg{ Positional: expr }) catch return ParseError.OutOfMemory;
}

pub fn parseSingleMetaInner(p: *Parser, start: u32): ParseError!u32 {
    const name = parseMetaIdent(p)?;
    let args = ManagedVec<u32>.init(p.alloc);
    if (p.check(TokenKind.LParen)) {
        * = p.bump()?;
        while (!p.check(TokenKind.RParen) and !p.isAtEnd()) {
            const aid = parseMetaArg(p)?;
            args.push(aid) catch return ParseError.OutOfMemory;
            if (p.check(TokenKind.Comma)) * = p.bump()?;
        }
        * = p.expect(TokenKind.RParen)?;
    }
    const end = p.peekSpan().start;
    const arange = p.pool.pushIdList(args.asSlice()) catch return ParseError.OutOfMemory;
    return p.pool.pushMetaItem(MetaItem{
        span: Span.new(start, end),
        name: name,
        args: arange,
    }) catch return ParseError.OutOfMemory;
}

pub fn parseMetaItemsImpl(p: *Parser): ParseError!IdRange {
    let list = ManagedVec<u32>.init(p.alloc);
    while (p.check(TokenKind.At)) {
        if (p.checkAt(1, TokenKind.LBracket)) {
            * = p.bump()?;
            * = p.expect(TokenKind.LBracket)?;
            while (!p.check(TokenKind.RBracket) and !p.isAtEnd()) {
                let start = p.peekSpan().start;
                if (p.check(TokenKind.At)) {
                    const t = p.bump()?;
                    start = t.span.start;
                }
                const mid = parseSingleMetaInner(p, start)?;
                list.push(mid) catch return ParseError.OutOfMemory;
                if (p.check(TokenKind.Comma)) * = p.bump()?;
            }
            * = p.expect(TokenKind.RBracket)?;
        } else {
            const at_span = p.expect(TokenKind.At)?;
            const mid = parseSingleMetaInner(p, at_span.start)?;
            list.push(mid) catch return ParseError.OutOfMemory;
        }
    }
    return p.pool.pushIdList(list.asSlice()) catch return ParseError.OutOfMemory;
}

// ============================================================================
// `meta`, `dec`, `macro`, `fuzz` Declarations
// ============================================================================

pub fn parseMetaDef(p: *Parser, meta_range: IdRange): ParseError!MetaDefId {
    const start = (p.expect(TokenKind.Meta)?).start;
    const ident = p.parseIdent()?;
    let params = ManagedVec<u32>.init(p.alloc);
    if (p.check(TokenKind.LParen)) {
        * = p.bump()?;
        while (!p.check(TokenKind.RParen) and !p.isAtEnd()) {
            const p_start = p.peekSpan().start;
            const p_ident = p.parseIdent()?;
            * = p.expect(TokenKind.Colon)?;
            const ty = parseType(p)?;
            let def_expr: ExprId = NO_NODE;
            if (p.check(TokenKind.Assign)) {
                * = p.bump()?;
                def_expr = parsePrimary(p)?;
            }
            const mpid = p.pool.pushMetaParam(MetaParam{
                span: Span.new(p_start, p.peekSpan().start),
                ident: p_ident,
                ty: ty,
                default_expr: def_expr,
            }) catch return ParseError.OutOfMemory;
            params.push(mpid) catch return ParseError.OutOfMemory;
            if (p.check(TokenKind.Comma)) * = p.bump()?;
        }
        * = p.expect(TokenKind.RParen)?;
    }
    if (p.check(TokenKind.Semicolon)) * = p.bump()?;
    const end = p.peekSpan().start;
    const prange = p.pool.pushIdList(params.asSlice()) catch return ParseError.OutOfMemory;
    return p.pool.pushMetaDef(MetaDef{
        span: Span.new(start, end),
        ident: ident,
        params: prange,
        meta: meta_range,
    }) catch return ParseError.OutOfMemory;
}

fn parseOptionalReturnTypeForDef(p: *Parser): ParseError!TypeId {
    if (p.check(TokenKind.Bang)) {
        * = p.bump()?;
        if (isErrorTypeRhsStart(p)) {
            const err_ty = parseErrorTypeRhs(p)?;
            let ok_ty: TypeId = NO_NODE;
            if (isTypeStartKind(p.peekKind()) and !p.check(TokenKind.LBrace) and !p.check(TokenKind.Semicolon)) {
                ok_ty = parseType(p)?;
            } else {
                ok_ty = p.pool.pushType(TypeNode.Void) catch return ParseError.OutOfMemory;
            }
            return p.pool.pushType(TypeNode{
                ResultType: ResultTypeNode{ ok_ty: ok_ty, err_ty: err_ty },
            }) catch return ParseError.OutOfMemory;
        }
        let ok_ty: TypeId = NO_NODE;
        if (isTypeStartKind(p.peekKind()) and !p.check(TokenKind.LBrace) and !p.check(TokenKind.Semicolon)) {
            ok_ty = parseType(p)?;
        } else {
            ok_ty = p.pool.pushType(TypeNode.Void) catch return ParseError.OutOfMemory;
        }
        return p.pool.pushType(TypeNode{ ErrorUnion: ok_ty }) catch return ParseError.OutOfMemory;
    }
    if (p.check(TokenKind.Colon) or p.check(TokenKind.Arrow)) {
        * = p.bump()?;
        return parseType(p);
    }
    if (isTypeStartKind(p.peekKind()) and !p.check(TokenKind.LBrace) and !p.check(TokenKind.Semicolon)) {
        return parseType(p);
    }
    return NO_NODE;
}

pub fn parseDecDef(p: *Parser, meta_range: IdRange): ParseError!DecDefId {
    const start = (p.expect(TokenKind.Dec)?).start;
    const ident = p.parseIdent()?;
    const params = parseParamsImpl(p)?;
    const ret_ty = parseOptionalReturnTypeForDef(p)?;
    const body = parseBlock(p)?;
    return p.pool.pushDecDef(DecDef{
        span: Span.new(start, body.span.end),
        ident: ident,
        params: params,
        return_type: ret_ty,
        body: body,
        meta: meta_range,
    }) catch return ParseError.OutOfMemory;
}

pub fn parseMacroDef(p: *Parser, meta_range: IdRange): ParseError!MacroDefId {
    const start = (p.expect(TokenKind.Macro)?).start;
    const ident = p.parseIdent()?;
    const params = parseParamsImpl(p)?;
    const ret_ty = parseOptionalReturnTypeForDef(p)?;
    * = p.expect(TokenKind.LBrace)?;
    let methods = ManagedVec<u32>.init(p.alloc);
    let body_stmts = ManagedVec<u32>.init(p.alloc);
    while (!p.check(TokenKind.RBrace) and !p.isAtEnd()) {
        let is_pub = true;
        if (p.check(TokenKind.Private)) {
            * = p.bump()?;
            is_pub = false;
        } else if (p.check(TokenKind.Export) or p.check(TokenKind.Pub)) {
            * = p.bump()?;
            is_pub = true;
        }
        if (p.check(TokenKind.Fn) or p.check(TokenKind.Async)) {
            const fspan = p.peekSpan();
            const fid = parseFunctionImpl(p, is_pub, false, false, false, IdRange.empty(), fspan)?;
            p.pool.funcs.items[fid as usize].is_pub = is_pub;
            methods.push(fid) catch return ParseError.OutOfMemory;
        } else {
            const sid = parseStmt(p)?;
            body_stmts.push(sid) catch return ParseError.OutOfMemory;
        }
    }
    const end = (p.expect(TokenKind.RBrace)?).end;
    const mrange = p.pool.pushIdList(methods.asSlice()) catch return ParseError.OutOfMemory;
    const srange = p.pool.pushIdList(body_stmts.asSlice()) catch return ParseError.OutOfMemory;
    return p.pool.pushMacroDef(MacroDef{
        span: Span.new(start, end),
        ident: ident,
        params: params,
        return_type: ret_ty,
        body: BlockStmt{ span: Span.new(start, end), body: srange },
        methods: mrange,
        meta: meta_range,
    }) catch return ParseError.OutOfMemory;
}

pub fn parseFuzzDecl(p: *Parser): ParseError!FuzzDeclId {
    const start_tok = p.bump()?;
    let name_ref = p.internSlice("fuzz_test")?;
    if (p.check(TokenKind.StringLiteral)) {
        const s_tok = p.bump()?;
        name_ref = p.internToken(s_tok)?;
    }
    let param_name = p.internSlice("input")?;
    let param_type: TypeId = NO_NODE;
    if (p.check(TokenKind.LParen)) {
        * = p.bump()?;
        if (!p.check(TokenKind.RParen)) {
            const p_ident = p.parseIdent()?;
            param_name = p_ident.sym;
            if (p.check(TokenKind.Colon)) {
                * = p.bump()?;
                param_type = parseType(p)?;
            }
        }
        * = p.expect(TokenKind.RParen)?;
    }
    const body = parseBlock(p)?;
    return p.pool.pushFuzz(FuzzDecl{
        span: Span.new(start_tok.span.start, body.span.end),
        name: name_ref,
        param_name: param_name,
        param_type: param_type,
        body: body,
    }) catch return ParseError.OutOfMemory;
}

// ============================================================================
// Function & Parameter Parsing (`parseFunctionImpl`, `parseParamsImpl`)
// ============================================================================

fn parseZigFnQualifiers(p: *Parser, meta: *ManagedVec<u32>): ParseError!void {
    while (p.check(TokenKind.Ident) and p.checkAt(1, TokenKind.LParen)) {
        const t = p.tokenText(p.peek());
        const is_qual = std.mem.eql(u8, t, "callconv") or std.mem.eql(u8, t, "align") or
            std.mem.eql(u8, t, "linksection") or std.mem.eql(u8, t, "addrspace");
        if (!is_qual) break;
        const start = p.peekSpan().start;
        const mid = parseSingleMetaInner(p, start)?;
        meta.push(mid) catch return ParseError.OutOfMemory;
    }
}

pub fn parseFunctionImpl(
    p: *Parser,
    is_pub_in: bool,
    is_async_in: bool,
    is_static_in: bool,
    is_unsafe_in: bool,
    meta_range: IdRange,
    start_span: Span,
): ParseError!FuncId {
    const start = start_span.start;
    let is_static = is_static_in;
    let is_async = is_async_in;
    let is_unsafe = is_unsafe_in;
    let is_pub = is_pub_in;
    let meta = ManagedVec<u32>.init(p.alloc);
    while (true) {
        const k = p.peekKind();
        if (k == TokenKind.Ident) {
            const t = p.tokenText(p.peek());
            if (std.mem.eql(u8, t, "inline") or std.mem.eql(u8, t, "extern") or std.mem.eql(u8, t, "noinline")) {
                const tok = p.bump()?;
                const sym = p.internToken(tok)?;
                const mid = p.pool.pushMetaItem(MetaItem{
                    span: tok.span,
                    name: Ident.new(tok.span, sym),
                    args: IdRange.empty(),
                }) catch return ParseError.OutOfMemory;
                meta.push(mid) catch return ParseError.OutOfMemory;
                continue;
            }
            break;
        }
        if (k == TokenKind.Export) {
            const sp = (p.bump()?).span;
            is_pub = true;
            const sym = p.internSlice("export")?;
            const mid = p.pool.pushMetaItem(MetaItem{
                span: sp,
                name: Ident.new(sp, sym),
                args: IdRange.empty(),
            }) catch return ParseError.OutOfMemory;
            meta.push(mid) catch return ParseError.OutOfMemory;
        } else if (k == TokenKind.Pub) {
            * = p.bump()?;
            is_pub = true;
        } else if (k == TokenKind.Private) {
            * = p.bump()?;
            is_pub = false;
        } else if (k == TokenKind.Static) {
            * = p.bump()?;
            is_static = true;
        } else if (k == TokenKind.Async) {
            * = p.bump()?;
            is_async = true;
        } else if (k == TokenKind.Unsafe) {
            * = p.bump()?;
            is_unsafe = true;
        } else {
            break;
        }
    }
    if (p.check(TokenKind.Fn)) {
        * = p.bump()?;
    }
    const ident = p.parseIdent()?;
    const generic_params = parseGenericParams(p)?;
    const params = parseParamsImpl(p)?;
    parseZigFnQualifiers(p, &meta)?;
    let ret_ty: TypeId = NO_NODE;
    if (p.check(TokenKind.Bang)) {
        * = p.bump()?;
        if (isErrorTypeRhsStart(p)) {
            const err_ty = parseErrorTypeRhs(p)?;
            let ok_ty: TypeId = NO_NODE;
            if (isTypeStartKind(p.peekKind()) and !p.check(TokenKind.LBrace) and !p.check(TokenKind.Semicolon)) {
                ok_ty = parseType(p)?;
            } else {
                ok_ty = p.pool.pushType(TypeNode.Void) catch return ParseError.OutOfMemory;
            }
            ret_ty = p.pool.pushType(TypeNode{
                ResultType: ResultTypeNode{ ok_ty: ok_ty, err_ty: err_ty },
            }) catch return ParseError.OutOfMemory;
        } else {
            let ok_ty: TypeId = NO_NODE;
            if (isTypeStartKind(p.peekKind()) and !p.check(TokenKind.LBrace) and !p.check(TokenKind.Semicolon)) {
                ok_ty = parseType(p)?;
            } else {
                ok_ty = p.pool.pushType(TypeNode.Void) catch return ParseError.OutOfMemory;
            }
            ret_ty = p.pool.pushType(TypeNode{ ErrorUnion: ok_ty }) catch return ParseError.OutOfMemory;
        }
    } else if (p.check(TokenKind.Colon) or p.check(TokenKind.Arrow)) {
        const colon_span = (p.bump()?).span;
        const ret_start = p.peekSpan().start;
        const ty = parseType(p)?;
        const ret_end = if (p.prev_token_end > ret_start) p.prev_token_end else ret_start;
        const tnode = p.pool.getType(ty);
        switch (tnode) {
            .Void => {
                p.pushDiag(
                    "E0122",
                    "redundant ': void' return type annotation",
                    Span.new(colon_span.start, ret_end),
                    "in CP, functions with no return value default to 'void' when the return type is omitted.",
                    "omit ': void' from all void functions (including '@c' extern declarations) to keep signatures concise.",
                    "remove ': void'",
                )?;
            },
            else => {},
        }
        ret_ty = ty;
    } else if (isTypeStartKind(p.peekKind()) and !p.check(TokenKind.LBrace) and !p.check(TokenKind.Semicolon)) {
        const ret_start = p.peekSpan().start;
        const ty = parseType(p)?;
        const ret_end = if (p.prev_token_end > ret_start) p.prev_token_end else ret_start;
        const tnode = p.pool.getType(ty);
        switch (tnode) {
            .Void => {
                p.pushDiag(
                    "E0122",
                    "redundant 'void' return type annotation",
                    Span.new(ret_start, ret_end),
                    "in CP, functions with no return value default to 'void' when the return type is omitted.",
                    "omit 'void' from all void functions to keep signatures concise.",
                    "remove 'void'",
                )?;
            },
            else => {
                let sbuf = OwnedBytes.init(p.alloc);
                sbuf.appendSlice("insert ':' before the return type: 'fn ") catch return ParseError.OutOfMemory;
                sbuf.appendSlice(p.pool.identText(p.source, ident)) catch return ParseError.OutOfMemory;
                sbuf.appendSlice("(...): ") catch return ParseError.OutOfMemory;
                typeToStr(p, ty, &sbuf)?;
                sbuf.appendByte('\'') catch return ParseError.OutOfMemory;
                p.pushDiag(
                    "E0116",
                    "missing ':' before function return type",
                    Span.new(ret_start, ret_end),
                    "Zig-style bare return type without ':' is abolished in CP.",
                    "in CP, all non-void function return types must be preceded by ':' (e.g. 'fn foo(): ReturnType').",
                    sbuf.asSlice(),
                )?;
            },
        }
        ret_ty = ty;
    }
    const trailing_meta = parseMetaItemsImpl(p)?;
    const tm_ids = p.pool.getIdSlice(trailing_meta);
    meta.appendSlice(tm_ids) catch return ParseError.OutOfMemory;
    parseZigFnQualifiers(p, &meta)?;
    const caller_meta_ids = p.pool.getIdSlice(meta_range);
    meta.appendSlice(caller_meta_ids) catch return ParseError.OutOfMemory;
    let body = BlockStmt.empty();
    let end: u32 = 0;
    if (p.check(TokenKind.Semicolon)) {
        const sp = (p.bump()?).span;
        body = BlockStmt{ span: sp, body: IdRange.empty() };
        end = sp.end;
    } else {
        body = parseBlock(p)?;
        end = body.span.end;
    }

    // Check abolished `self`/`this` receiver & auto-deduce mutable value copy vs mutable ref
    const pids = p.pool.getIdSlice(params);
    if (pids.len > 0) {
        const first = p.pool.getParam(pids[0]);
        const ftxt = p.pool.identText(p.source, first.ident);
        if (std.mem.eql(u8, ftxt, "self") or std.mem.eql(u8, ftxt, "this")) {
            p.pushDiag(
                "E0121",
                "abolished receiver 'self'/'this' in method",
                first.span,
                "Zig 'self' and TypeScript 'this' are abolished in CP to enforce a single unified receiver syntax.",
                "in CP, omit the receiver for read-only methods, use '*_' for mutable methods, or 'move _' for consuming methods, and access instance members via '_.field'.",
                "replace 'self'/'this' with '_' / '*_' / 'move _'",
            )?;
        }
    } else {
        const bad_span = blockFindIdentSpan(p, body, "self") ?? blockFindIdentSpan(p, body, "this");
        if (bs := bad_span) {
            p.pushDiag(
                "E0121",
                "abolished receiver 'self'/'this' in function/method",
                bs,
                "Zig 'self' and TypeScript 'this' are abolished in CP.",
                "in CP, access current instance members via '_.' instead of 'self.' or 'this.'.",
                "replace 'self'/'this' with '_'",
            )?;
        }
    }
    if (body.body.len > 0) {
        let i: usize = 0;
        while (i < pids.len) : (i += 1) {
            const pid = pids[i] as usize;
            let prm = p.pool.params.items[pid];
            const ptxt = p.pool.identText(p.source, prm.ident);
            if (!std.mem.eql(u8, ptxt, "_") and !std.mem.eql(u8, ptxt, "self") and !std.mem.eql(u8, ptxt, "this")) {
                const pty = p.pool.getType(prm.ty);
                switch (pty) {
                    .BorrowType bt => {
                        if (bt.is_mut and blockAssignsIdentDirectly(p, body, ptxt) and !blockDerefsIdent(p, body, ptxt)) {
                            prm.ty = bt.inner;
                            prm.is_mut = true;
                            p.pool.params.items[pid] = prm;
                        }
                    },
                    else => {},
                }
            }
        }
    }

    const mrange = p.pool.pushIdList(meta.asSlice()) catch return ParseError.OutOfMemory;
    return p.pool.pushFunc(Function{
        span: Span.new(start, end),
        ident: ident,
        generic_params: generic_params,
        params: params,
        return_type: ret_ty,
        body: body,
        is_async: is_async,
        is_static: is_static,
        is_unsafe: is_unsafe,
        meta: mrange,
        is_pub: is_pub,
    }) catch return ParseError.OutOfMemory;
}

fn isReceiverLikeName(s: []const u8): bool {
    return std.mem.eql(u8, s, "this") or std.mem.eql(u8, s, "_") or
        std.mem.eql(u8, s, "next") or std.mem.eql(u8, s, "target");
}

fn metaRangeHasName(p: *Parser, range: IdRange, name: []const u8): bool {
    const ids = p.pool.getIdSlice(range);
    let i: usize = 0;
    while (i < ids.len) : (i += 1) {
        const m = p.pool.getMetaItem(ids[i]);
        if (std.mem.eql(u8, p.pool.identText(p.source, m.name), name)) return true;
    }
    return false;
}

pub fn parseParamsImpl(p: *Parser): ParseError!IdRange {
    * = p.expect(TokenKind.LParen)?;
    let params = ManagedVec<u32>.init(p.alloc);
    while (!p.check(TokenKind.RParen) and !p.isAtEnd()) {
        const meta = parseMetaItemsImpl(p)?;
        if (p.check(TokenKind.DotDotDot)) {
            const dot_span = (p.bump()?).span;
            const sym = p.internSlice("...")?;
            const any_ty = p.pool.pushType(TypeNode.Any) catch return ParseError.OutOfMemory;
            const pid = p.pool.pushParam(Param{
                span: dot_span,
                ident: Ident.new(dot_span, sym),
                ty: any_ty,
                is_comptime: false,
                is_noalias: false,
                is_mut: false,
                is_move: false,
                meta: meta,
                default_expr: NO_NODE,
            }) catch return ParseError.OutOfMemory;
            params.push(pid) catch return ParseError.OutOfMemory;
            if (p.check(TokenKind.Comma)) * = p.bump()?;
            continue;
        }
        let is_mut = false;
        let is_move = false;
        let is_comptime = metaRangeHasName(p, meta, "comptime");
        let is_noalias = metaRangeHasName(p, meta, "noalias");
        while (p.check(TokenKind.Ident)) {
            const t = p.tokenText(p.peek());
            const nk = p.peekKindAt(1);
            const is_delim = nk == TokenKind.Colon or nk == TokenKind.Comma or nk == TokenKind.RParen or nk == TokenKind.Assign;
            if (std.mem.eql(u8, t, "comptime") and !is_delim) {
                * = p.bump()?;
                is_comptime = true;
            } else if (std.mem.eql(u8, t, "noalias") and !is_delim) {
                * = p.bump()?;
                is_noalias = true;
            } else {
                break;
            }
        }
        let had_prefix_mut_or_let = false;
        if (p.check(TokenKind.Mut)) {
            const sp = (p.bump()?).span;
            is_mut = true;
            had_prefix_mut_or_let = true;
            p.pushDiag(
                "E0104",
                "abolished keyword 'mut' in parameter declaration",
                sp,
                "'mut' is Rust legacy syntax and is abolished in CP.",
                "in CP, use '*_' for mutable method receivers, or 'param: *T' for mutable parameters.",
                "replace 'mut _' with '*_', or 'mut x: T' with 'x: *T'",
            )?;
        } else if (p.check(TokenKind.Let)) {
            const sp = (p.bump()?).span;
            is_mut = true;
            had_prefix_mut_or_let = true;
            p.pushDiag(
                "E0104",
                "'let' modifier is not allowed in function parameters",
                sp,
                "'let' is only used for mutable local variables inside function bodies.",
                "in CP, declare mutable parameters using 'param: *T'.",
                "replace 'let x: T' with 'x: *T'",
            )?;
        } else if (p.check(TokenKind.Move) or p.check(TokenKind.Own)) {
            * = p.bump()?;
            is_move = true;
        } else if (p.check(TokenKind.Star)) {
            const star_span = (p.bump()?).span;
            is_mut = true;
            const p_ident = p.parseIdent()?;
            const ptxt = p.pool.identText(p.source, p_ident);
            if (!isReceiverLikeName(ptxt) and !std.mem.eql(u8, ptxt, "self")) {
                p.pushDiag(
                    "E0125",
                    "prefix '*' on named parameter is not allowed",
                    Span.new(star_span.start, p_ident.span.end),
                    "prefix '*_' is reserved exclusively for container method receivers; named parameters must place '*T' in the type position.",
                    "write 'param: *T' for mutable parameters.",
                    "change '*param: T' to 'param: *T'",
                )?;
            }
            let ty: TypeId = NO_NODE;
            if (isReceiverLikeName(ptxt) and !p.check(TokenKind.Colon)) {
                ty = p.pool.pushType(TypeNode.Any) catch return ParseError.OutOfMemory;
            } else if (p.check(TokenKind.Colon)) {
                * = p.bump()?;
                ty = parseType(p)?;
            } else {
                ty = p.pool.pushType(TypeNode.Any) catch return ParseError.OutOfMemory;
            }
            if (!std.mem.eql(u8, ptxt, "this") and !std.mem.eql(u8, ptxt, "_")) {
                const tnode = p.pool.getType(ty);
                let wrap = true;
                switch (tnode) {
                    .BorrowType => { wrap = false; },
                    .RawPtr => { wrap = false; },
                    .Any => { wrap = false; },
                    else => {},
                }
                if (wrap) {
                    ty = p.pool.pushType(TypeNode{
                        BorrowType: BorrowTypeNode{ inner: ty, is_mut: true, lifetimes: IdRange.empty() },
                    }) catch return ParseError.OutOfMemory;
                }
            }
            let def_expr: ExprId = NO_NODE;
            if (p.check(TokenKind.Assign)) {
                * = p.bump()?;
                def_expr = parsePrimary(p)?;
            }
            const pid = p.pool.pushParam(Param{
                span: p_ident.span,
                ident: p_ident,
                ty: ty,
                is_comptime: is_comptime,
                is_noalias: is_noalias,
                is_mut: is_mut,
                is_move: is_move,
                meta: meta,
                default_expr: def_expr,
            }) catch return ParseError.OutOfMemory;
            params.push(pid) catch return ParseError.OutOfMemory;
            if (p.check(TokenKind.Comma)) * = p.bump()?;
            continue;
        } else if (p.check(TokenKind.Ampersand)) {
            * = p.bump()?;
            if (p.check(TokenKind.Mut)) {
                * = p.bump()?;
                is_mut = true;
            }
            const p_ident = p.parseIdent()?;
            const ptxt = p.pool.identText(p.source, p_ident);
            let ty: TypeId = NO_NODE;
            if (isReceiverLikeName(ptxt) and !p.check(TokenKind.Colon)) {
                ty = p.pool.pushType(TypeNode.Any) catch return ParseError.OutOfMemory;
            } else if (p.check(TokenKind.Colon)) {
                * = p.bump()?;
                ty = parseType(p)?;
            } else {
                ty = p.pool.pushType(TypeNode.Any) catch return ParseError.OutOfMemory;
            }
            if (!std.mem.eql(u8, ptxt, "this") and !std.mem.eql(u8, ptxt, "_")) {
                const tnode = p.pool.getType(ty);
                let wrap = true;
                switch (tnode) {
                    .BorrowType => { wrap = false; },
                    .RawPtr => { wrap = false; },
                    .Any => { wrap = false; },
                    else => {},
                }
                if (wrap) {
                    ty = p.pool.pushType(TypeNode{
                        BorrowType: BorrowTypeNode{ inner: ty, is_mut: is_mut, lifetimes: IdRange.empty() },
                    }) catch return ParseError.OutOfMemory;
                }
            }
            let def_expr: ExprId = NO_NODE;
            if (p.check(TokenKind.Assign)) {
                * = p.bump()?;
                def_expr = parsePrimary(p)?;
            }
            const pid = p.pool.pushParam(Param{
                span: p_ident.span,
                ident: p_ident,
                ty: ty,
                is_comptime: is_comptime,
                is_noalias: is_noalias,
                is_mut: is_mut,
                is_move: is_move,
                meta: meta,
                default_expr: def_expr,
            }) catch return ParseError.OutOfMemory;
            params.push(pid) catch return ParseError.OutOfMemory;
            if (p.check(TokenKind.Comma)) * = p.bump()?;
            continue;
        }
        const p_ident = p.parseIdent()?;
        const ptxt = p.pool.identText(p.source, p_ident);
        if (std.mem.eql(u8, ptxt, "_") and !is_mut and !is_move and !had_prefix_mut_or_let and !p.check(TokenKind.Colon)) {
            p.pushDiag(
                "E0123",
                "redundant read-only receiver '_' in method parameter list",
                p_ident.span,
                "in CP, instance methods have read-only receiver '_' by default when omitted.",
                "omit '_' from the parameter list for read-only methods (e.g. 'fn foo()'), or use '*_' if the method mutates the instance.",
                "remove '_' from the parameter list",
            )?;
        }
        let ty: TypeId = NO_NODE;
        if (isReceiverLikeName(ptxt) and !p.check(TokenKind.Colon)) {
            ty = p.pool.pushType(TypeNode.Any) catch return ParseError.OutOfMemory;
        } else if (p.check(TokenKind.Colon)) {
            * = p.bump()?;
            if (p.check(TokenKind.Move) or p.check(TokenKind.Own)) {
                const mv_span = (p.bump()?).span;
                is_move = true;
                p.pushDiag(
                    "E0125",
                    "'move'/'own' modifier must be placed before the parameter name",
                    mv_span,
                    "'move' and 'own' are ownership transfer modifiers, not part of the type.",
                    "place 'move' or 'own' before the parameter name: 'move v: T' or 'own v: *T'.",
                    "move modifier before parameter name",
                )?;
            }
            ty = parseType(p)?;
        } else {
            ty = p.pool.pushType(TypeNode.Any) catch return ParseError.OutOfMemory;
        }
        const tnode = p.pool.getType(ty);
        switch (tnode) {
            .BorrowType bt => {
                if (bt.is_mut) is_mut = true;
            },
            else => {},
        }
        let def_expr: ExprId = NO_NODE;
        if (p.check(TokenKind.Assign)) {
            * = p.bump()?;
            def_expr = parsePrimary(p)?;
        }
        const pid = p.pool.pushParam(Param{
            span: p_ident.span,
            ident: p_ident,
            ty: ty,
            is_comptime: is_comptime,
            is_noalias: is_noalias,
            is_mut: is_mut,
            is_move: is_move,
            meta: meta,
            default_expr: def_expr,
        }) catch return ParseError.OutOfMemory;
        params.push(pid) catch return ParseError.OutOfMemory;
        if (p.check(TokenKind.Comma)) * = p.bump()?;
    }
    * = p.expect(TokenKind.RParen)?;
    return p.pool.pushIdList(params.asSlice()) catch return ParseError.OutOfMemory;
}

// ============================================================================
// AST Receiver / Direct-Assign / Deref Analysis Helpers
// ============================================================================

fn blockAssignsIdentDirectly(p: *Parser, blk: BlockStmt, target: []const u8): bool {
    const sids = p.pool.getIdSlice(blk.body);
    let i: usize = 0;
    while (i < sids.len) : (i += 1) {
        if (stmtAssignsIdentDirectly(p, sids[i], target)) return true;
    }
    return false;
}

fn stmtAssignsIdentDirectly(p: *Parser, sid: StmtId, target: []const u8): bool {
    if (sid == NO_NODE) return false;
    const st = p.pool.getStmt(sid);
    switch (st) {
        .Expr eid => { return exprAssignsIdentDirectly(p, eid, target); },
        .Block b => { return blockAssignsIdentDirectly(p, b, target); },
        .UnsafeBlock b => { return blockAssignsIdentDirectly(p, b, target); },
        .ArenaBlock b => { return blockAssignsIdentDirectly(p, b, target); },
        .ComptimeBlock b => { return blockAssignsIdentDirectly(p, b, target); },
        .If iid => {
            const ifs = p.pool.getIfStmt(iid);
            return exprAssignsIdentDirectly(p, ifs.cond, target) or
                stmtAssignsIdentDirectly(p, ifs.cons, target) or
                stmtAssignsIdentDirectly(p, ifs.alt, target);
        },
        .While wid => {
            const ws = p.pool.getWhileStmt(wid);
            return exprAssignsIdentDirectly(p, ws.cond, target) or
                exprAssignsIdentDirectly(p, ws.continue_expr, target) or
                stmtAssignsIdentDirectly(p, ws.body, target);
        },
        .For fid => { return stmtAssignsIdentDirectly(p, p.pool.getForStmt(fid).body, target); },
        .Match mid => {
            const m = p.pool.getMatchExpr(mid);
            const aids = p.pool.getIdSlice(m.arms);
            let i: usize = 0;
            while (i < aids.len) : (i += 1) {
                if (stmtAssignsIdentDirectly(p, p.pool.getMatchArm(aids[i]).body, target)) return true;
            }
            return false;
        },
        .Defer d => { return stmtAssignsIdentDirectly(p, d, target); },
        .ErrDefer d => { return stmtAssignsIdentDirectly(p, d, target); },
        .TryCatch tcid => {
            const tc = p.pool.getTryCatch(tcid);
            return blockAssignsIdentDirectly(p, tc.try_block, target) or
                stmtAssignsIdentDirectly(p, tc.catch_body, target);
        },
        else => { return false; },
    }
}

fn exprAssignsIdentDirectly(p: *Parser, eid: ExprId, target: []const u8): bool {
    if (eid == NO_NODE) return false;
    const node = p.pool.getExpr(eid);
    switch (node) {
        .Bin b => {
            if (b.op == BinaryOp.Assign) {
                const lnode = p.pool.getExpr(b.left);
                switch (lnode) {
                    .Ident id => {
                        if (std.mem.eql(u8, p.pool.identText(p.source, id), target)) return true;
                    },
                    else => {},
                }
            }
            return exprAssignsIdentDirectly(p, b.left, target) or exprAssignsIdentDirectly(p, b.right, target);
        },
        .LabeledBlock lbid => { return blockAssignsIdentDirectly(p, p.pool.getLabeledBlock(lbid).block, target); },
        .Unsafe b => { return blockAssignsIdentDirectly(p, b, target); },
        .Arena b => { return blockAssignsIdentDirectly(p, b, target); },
        .Comptime b => { return blockAssignsIdentDirectly(p, b, target); },
        else => { return false; },
    }
}

fn blockDerefsIdent(p: *Parser, blk: BlockStmt, target: []const u8): bool {
    const sids = p.pool.getIdSlice(blk.body);
    let i: usize = 0;
    while (i < sids.len) : (i += 1) {
        if (stmtDerefsIdent(p, sids[i], target)) return true;
    }
    return false;
}

fn stmtDerefsIdent(p: *Parser, sid: StmtId, target: []const u8): bool {
    if (sid == NO_NODE) return false;
    const st = p.pool.getStmt(sid);
    switch (st) {
        .Expr eid => { return exprDerefsIdent(p, eid, target); },
        .Var vid => { return exprDerefsIdent(p, p.pool.getVarDecl(vid).init_expr, target); },
        .Return r => { return exprDerefsIdent(p, r.arg, target); },
        .Block b => { return blockDerefsIdent(p, b, target); },
        .UnsafeBlock b => { return blockDerefsIdent(p, b, target); },
        .ArenaBlock b => { return blockDerefsIdent(p, b, target); },
        .ComptimeBlock b => { return blockDerefsIdent(p, b, target); },
        .If iid => {
            const ifs = p.pool.getIfStmt(iid);
            return exprDerefsIdent(p, ifs.cond, target) or
                stmtDerefsIdent(p, ifs.cons, target) or
                stmtDerefsIdent(p, ifs.alt, target);
        },
        .While wid => {
            const ws = p.pool.getWhileStmt(wid);
            return exprDerefsIdent(p, ws.cond, target) or
                exprDerefsIdent(p, ws.continue_expr, target) or
                stmtDerefsIdent(p, ws.body, target);
        },
        .For fid => {
            const fs = p.pool.getForStmt(fid);
            return exprDerefsIdent(p, fs.expr, target) or stmtDerefsIdent(p, fs.body, target);
        },
        .Match mid => {
            const m = p.pool.getMatchExpr(mid);
            if (exprDerefsIdent(p, m.disc, target)) return true;
            const aids = p.pool.getIdSlice(m.arms);
            let i: usize = 0;
            while (i < aids.len) : (i += 1) {
                if (stmtDerefsIdent(p, p.pool.getMatchArm(aids[i]).body, target)) return true;
            }
            return false;
        },
        .Defer d => { return stmtDerefsIdent(p, d, target); },
        .ErrDefer d => { return stmtDerefsIdent(p, d, target); },
        .TryCatch tcid => {
            const tc = p.pool.getTryCatch(tcid);
            return blockDerefsIdent(p, tc.try_block, target) or stmtDerefsIdent(p, tc.catch_body, target);
        },
        else => { return false; },
    }
}

fn exprRangeDerefsIdent(p: *Parser, range: IdRange, target: []const u8): bool {
    const ids = p.pool.getIdSlice(range);
    let i: usize = 0;
    while (i < ids.len) : (i += 1) {
        if (exprDerefsIdent(p, ids[i], target)) return true;
    }
    return false;
}

fn exprDerefsIdent(p: *Parser, eid: ExprId, target: []const u8): bool {
    if (eid == NO_NODE) return false;
    const node = p.pool.getExpr(eid);
    switch (node) {
        .Deref inner => {
            const inode = p.pool.getExpr(inner);
            switch (inode) {
                .Ident id => {
                    if (std.mem.eql(u8, p.pool.identText(p.source, id), target)) return true;
                },
                else => {},
            }
            return exprDerefsIdent(p, inner, target);
        },
        .Bin b => { return exprDerefsIdent(p, b.left, target) or exprDerefsIdent(p, b.right, target); },
        .Call c => { return exprDerefsIdent(p, c.callee, target) or exprRangeDerefsIdent(p, c.args, target); },
        .OptCall c => { return exprDerefsIdent(p, c.callee, target) or exprRangeDerefsIdent(p, c.args, target); },
        .New c => { return exprDerefsIdent(p, c.callee, target) or exprRangeDerefsIdent(p, c.args, target); },
        .Builtin b => { return exprRangeDerefsIdent(p, b.args, target); },
        .Member mid => { return exprDerefsIdent(p, p.pool.getMemberExpr(mid).obj, target); },
        .OptMember mid => { return exprDerefsIdent(p, p.pool.getMemberExpr(mid).obj, target); },
        .Index idx => { return exprDerefsIdent(p, idx.obj, target) or exprDerefsIdent(p, idx.index, target); },
        .Slice s => { return exprDerefsIdent(p, s.obj, target) or exprDerefsIdent(p, s.start, target) or exprDerefsIdent(p, s.end, target); },
        .Question e => { return exprDerefsIdent(p, e, target); },
        .ErrWrap e => { return exprDerefsIdent(p, e, target); },
        .BoxNew e => { return exprDerefsIdent(p, e, target); },
        .Await e => { return exprDerefsIdent(p, e, target); },
        .Move e => { return exprDerefsIdent(p, e, target); },
        .Borrow b => { return exprDerefsIdent(p, b.expr, target); },
        .Unwrap e => { return exprDerefsIdent(p, e, target); },
        .BitNot e => { return exprDerefsIdent(p, e, target); },
        .Neg e => { return exprDerefsIdent(p, e, target); },
        .ComptimeExpr e => { return exprDerefsIdent(p, e, target); },
        .ReflectOf ro => { return exprDerefsIdent(p, ro.expr, target); },
        .Cast c => { return exprDerefsIdent(p, c.expr, target); },
        .Downcast did => { return exprDerefsIdent(p, p.pool.getDowncastExpr(did).obj, target); },
        .QuestionFallback qf => { return exprDerefsIdent(p, qf.expr, target) or exprDerefsIdent(p, qf.fallback, target); },
        .NullCoalesce nc => { return exprDerefsIdent(p, nc.left, target) or exprDerefsIdent(p, nc.right, target); },
        .Catch cid => {
            const c = p.pool.getCatchExpr(cid);
            return exprDerefsIdent(p, c.expr, target) or stmtDerefsIdent(p, c.body, target);
        },
        .Array r => { return exprRangeDerefsIdent(p, r, target); },
        .ArrayRepeat ar => { return exprDerefsIdent(p, ar.val, target) or exprDerefsIdent(p, ar.count, target); },
        .Range r => { return exprDerefsIdent(p, r.start, target) or exprDerefsIdent(p, r.end, target); },
        .If iid => {
            const ie = p.pool.getIfExpr(iid);
            return exprDerefsIdent(p, ie.cond, target) or exprDerefsIdent(p, ie.cons, target) or exprDerefsIdent(p, ie.alt, target);
        },
        .Match mid => {
            const m = p.pool.getMatchExpr(mid);
            if (exprDerefsIdent(p, m.disc, target)) return true;
            const aids = p.pool.getIdSlice(m.arms);
            let i: usize = 0;
            while (i < aids.len) : (i += 1) {
                if (stmtDerefsIdent(p, p.pool.getMatchArm(aids[i]).body, target)) return true;
            }
            return false;
        },
        .LabeledBlock lbid => { return blockDerefsIdent(p, p.pool.getLabeledBlock(lbid).block, target); },
        .Unsafe b => { return blockDerefsIdent(p, b, target); },
        .Arena b => { return blockDerefsIdent(p, b, target); },
        .Comptime b => { return blockDerefsIdent(p, b, target); },
        else => { return false; },
    }
}

fn blockFindIdentSpan(p: *Parser, blk: BlockStmt, target: []const u8): Span? {
    const sids = p.pool.getIdSlice(blk.body);
    let i: usize = 0;
    while (i < sids.len) : (i += 1) {
        if (sp := stmtFindIdentSpan(p, sids[i], target)) return sp;
    }
    return null;
}

fn stmtFindIdentSpan(p: *Parser, sid: StmtId, target: []const u8): Span? {
    if (sid == NO_NODE) return null;
    const st = p.pool.getStmt(sid);
    switch (st) {
        .Expr eid => { return exprFindIdentSpan(p, eid, target); },
        .Var vid => { return exprFindIdentSpan(p, p.pool.getVarDecl(vid).init_expr, target); },
        .Return r => { return exprFindIdentSpan(p, r.arg, target); },
        .Block b => { return blockFindIdentSpan(p, b, target); },
        .UnsafeBlock b => { return blockFindIdentSpan(p, b, target); },
        .ArenaBlock b => { return blockFindIdentSpan(p, b, target); },
        .ComptimeBlock b => { return blockFindIdentSpan(p, b, target); },
        .If iid => {
            const ifs = p.pool.getIfStmt(iid);
            if (sp := exprFindIdentSpan(p, ifs.cond, target)) return sp;
            if (sp := stmtFindIdentSpan(p, ifs.cons, target)) return sp;
            return stmtFindIdentSpan(p, ifs.alt, target);
        },
        .While wid => {
            const ws = p.pool.getWhileStmt(wid);
            if (sp := exprFindIdentSpan(p, ws.cond, target)) return sp;
            return stmtFindIdentSpan(p, ws.body, target);
        },
        .For fid => {
            const fs = p.pool.getForStmt(fid);
            if (sp := exprFindIdentSpan(p, fs.expr, target)) return sp;
            return stmtFindIdentSpan(p, fs.body, target);
        },
        else => { return null; },
    }
}

fn exprFindIdentSpan(p: *Parser, eid: ExprId, target: []const u8): Span? {
    if (eid == NO_NODE) return null;
    const node = p.pool.getExpr(eid);
    switch (node) {
        .Ident id => {
            if (std.mem.eql(u8, p.pool.identText(p.source, id), target)) return id.span;
            return null;
        },
        .Member mid => { return exprFindIdentSpan(p, p.pool.getMemberExpr(mid).obj, target); },
        .OptMember mid => { return exprFindIdentSpan(p, p.pool.getMemberExpr(mid).obj, target); },
        .Bin b => {
            if (sp := exprFindIdentSpan(p, b.left, target)) return sp;
            return exprFindIdentSpan(p, b.right, target);
        },
        .Call c => {
            if (sp := exprFindIdentSpan(p, c.callee, target)) return sp;
            const aids = p.pool.getIdSlice(c.args);
            let i: usize = 0;
            while (i < aids.len) : (i += 1) {
                if (sp := exprFindIdentSpan(p, aids[i], target)) return sp;
            }
            return null;
        },
        .Index idx => {
            if (sp := exprFindIdentSpan(p, idx.obj, target)) return sp;
            return exprFindIdentSpan(p, idx.index, target);
        },
        .Deref inner => { return exprFindIdentSpan(p, inner, target); },
        .Unwrap inner => { return exprFindIdentSpan(p, inner, target); },
        .Question inner => { return exprFindIdentSpan(p, inner, target); },
        else => { return null; },
    }
}
