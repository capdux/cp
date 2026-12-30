// cpc_cp/src/parser/stmt.cp
// Complete 1:1 lossless CP statement parser matching cpc/src/parser/stmt.rs.
// Exports: parseBlock, parseStmt, parseVarDecl, parseMatchExpr,
//          parseWhileStmt, parseWhileStmtAfterKw, parseIfStmt, parseForStmt.

import std from "std";
import { OwnedBytes, ManagedVec } from "cap:col";
import { Span, NO_NODE } from "../span.cp";
import { Token, TokenKind } from "../token.cp";
import {
    StrRef, IdRange, Ident,
    StmtId, VarDeclId, IfStmtId, WhileStmtId, ForStmtId, TryCatchStmtId,
    PatternId, TypeId, ExprId, MatchExprId, FuzzDeclId,
    BlockStmt, FuzzDecl, VarDeclKind, VarDecl, ReturnStmt,
    IfStmt, WhileStmt, IterMode, ForStmt, TryCatchStmt, Stmt,
    MatchExpr, MatchArm, Pattern, Lit, TypeNode,
    ZigEscapeExpr, RangeExpr, SpanOptExpr,
    LabeledContinueExpr, LabeledBreakExpr, LabeledBlockExpr, Expr
} from "../ast.cp";
import { Parser, ParseError } from "./state.cp";
import { parseType } from "./types.cp";
import { trimAsciiSlice } from "./types_ext.cp";
import { parsePattern } from "./pattern.cp";
import { parseExpr } from "./expr.cp";
import { isMatchExprAtCurrent } from "./primary.cp";
import { parseFunction, parseMetaItems } from "./decl.cp";

fn pushStmt(p: *Parser, node: Stmt): ParseError!StmtId {
    return p.pool.pushStmt(node) catch return ParseError.OutOfMemory;
}

fn pushExpr(p: *Parser, node: Expr): ParseError!ExprId {
    return p.pool.pushExpr(node) catch return ParseError.OutOfMemory;
}

fn pushDiagWithEdit(
    p: *Parser,
    code: []const u8,
    msg: []const u8,
    span: Span,
    cause: []const u8,
    help: []const u8,
    suggestion: []const u8,
    has_edit: bool,
    edit_start: u32,
    edit_end: u32,
    edit_rep: []const u8,
): ParseError!void {
    if (p.suppress_errors) return;
    if (p.diags.count() >= p.limits.max_diagnostics) return;
    const idx = p.diags.add(code, msg) catch return ParseError.OutOfMemory;
    p.diags.setSpan(idx, span);
    p.diags.setCause(idx, cause) catch return ParseError.OutOfMemory;
    p.diags.setHelp(idx, help) catch return ParseError.OutOfMemory;
    p.diags.setSuggestion(idx, suggestion) catch return ParseError.OutOfMemory;
    if (has_edit) {
        p.diags.addEdit(idx, edit_start, edit_end, edit_rep) catch return ParseError.OutOfMemory;
    }
}

fn isKeywordIdent(p: *Parser, offset: usize, name: []const u8): bool {
    const tok = p.peekAt(offset);
    return tok.kind == TokenKind.Ident and std.mem.eql(u8, p.tokenText(tok), name);
}

fn isVarDeclKw(kind: TokenKind): bool {
    return kind == TokenKind.Let or kind == TokenKind.Const or kind == TokenKind.Var or kind == TokenKind.ThreadLocal;
}

fn parseFuzzStmt(p: *Parser): ParseError!FuzzDeclId {
    const start_tok = p.bump()?;
    let name = p.internSlice("fuzz_test")?;
    if (p.check(TokenKind.StringLiteral)) {
        const s_tok = p.bump()?;
        name = p.internToken(s_tok)?;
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
        name: name,
        param_name: param_name,
        param_type: param_type,
        body: body,
    }) catch return ParseError.OutOfMemory;
}

pub fn parseStmt(p: *Parser): ParseError!StmtId {
    const saved_rec = p.enterStmt()?;
    defer { p.leaveStmt(saved_rec); }
    return parseStmtInner(p);
}

fn parseStmtInner(p: *Parser): ParseError!StmtId {
    // comptime / inline prefixed statements
    if (isKeywordIdent(p, 0, "comptime") or isKeywordIdent(p, 0, "inline")) {
        const is_inline = isKeywordIdent(p, 0, "inline");
        const nk = p.peekKindAt(1);
        if (nk == TokenKind.LBrace) {
            * = p.bump()?; // consume 'comptime'
            const blk = parseBlock(p)?;
            return pushStmt(p, Stmt{ ComptimeBlock: blk });
        }
        if (!is_inline and (nk == TokenKind.If or isKeywordIdent(p, 1, "if"))) {
            * = p.bump()?;
            const iid = parseIfStmtWithComptime(p, true)?;
            return pushStmt(p, Stmt{ If: iid });
        }
        if (nk == TokenKind.For or isKeywordIdent(p, 1, "for")) {
            * = p.bump()?;
            const fid = parseForStmtFull(p, true, null)?;
            return pushStmt(p, Stmt{ For: fid });
        }
        if (nk == TokenKind.While) {
            * = p.bump()?;
            const wid = parseWhileStmtFull(p, null, is_inline)?;
            return pushStmt(p, Stmt{ While: wid });
        }
        if (nk == TokenKind.Var or nk == TokenKind.Let or nk == TokenKind.Const) {
            const vid = parseVarDecl(p, nk == TokenKind.Const, false, false, nk == TokenKind.Var, p.peekSpan())?;
            return pushStmt(p, Stmt{ Var: vid });
        }
    }

    // extern let/const/var/threadlocal
    if (isKeywordIdent(p, 0, "extern") and isVarDeclKw(p.peekKindAt(1))) {
        const start_sp = p.peekSpan();
        * = p.bump()?; // consume 'extern'
        const nk = p.peekKind();
        const vid = parseVarDecl(p, nk == TokenKind.Const, false, nk == TokenKind.ThreadLocal, nk == TokenKind.Var, start_sp)?;
        p.pool.var_decls.items[vid as usize].is_extern = true;
        p.pool.var_decls.items[vid as usize].is_c = true;
        return pushStmt(p, Stmt{ Var: vid });
    }

    // Labeled loops / blocks: label: while / for / { ... }
    if (p.check(TokenKind.Ident) and p.checkAt(1, TokenKind.Colon)) {
        const k2 = p.peekKindAt(2);
        if (k2 == TokenKind.While or k2 == TokenKind.For or isKeywordIdent(p, 2, "for") or k2 == TokenKind.LBrace) {
            const label = p.parseIdent()?;
            * = p.bump()?; // ':'
            if (k2 == TokenKind.While) {
                const wid = parseWhileStmtFull(p, label, false)?;
                return pushStmt(p, Stmt{ While: wid });
            }
            if (k2 == TokenKind.For or isKeywordIdent(p, 0, "for")) {
                const fid = parseForStmtFull(p, false, label)?;
                return pushStmt(p, Stmt{ For: fid });
            }
            const blk = parseBlock(p)?;
            const lbid = p.pool.pushLabeledBlock(LabeledBlockExpr{
                label: label,
                block: blk,
            }) catch return ParseError.OutOfMemory;
            const eid = pushExpr(p, Expr{ LabeledBlock: lbid })?;
            return pushStmt(p, Stmt{ Expr: eid });
        }
    }

    // Discard assignment: * = expr;
    if (p.check(TokenKind.Star) and p.checkAt(1, TokenKind.Assign)) {
        const star_tok = p.bump()?;
        * = p.bump()?; // '='
        const expr = parseExpr(p)?;
        if (p.check(TokenKind.Semicolon)) {
            * = p.bump()?;
        }
        const end_pos = if (p.prev_token_end > star_tok.span.end) p.prev_token_end else star_tok.span.end;
        const wild = p.pool.pushPattern(Pattern.Wildcard) catch return ParseError.OutOfMemory;
        const vid = p.pool.pushVarDecl(VarDecl{
            span: Span.new(star_tok.span.start, end_pos),
            kind: VarDeclKind.Let,
            pat: wild,
            ty: NO_NODE,
            init_expr: expr,
        }) catch return ParseError.OutOfMemory;
        return pushStmt(p, Stmt{ Var: vid });
    }

    const k = p.peekKind();
    if (k == TokenKind.Fn) {
        const start_sp = p.peekSpan();
        const fn_id = parseFunction(p, false, false, false, false, IdRange.empty(), start_sp)?;
        return pushStmt(p, Stmt{ Func: fn_id });
    }
    if (isVarDeclKw(k)) {
        const start_sp = p.peekSpan();
        const vid = parseVarDecl(p, k == TokenKind.Const, false, k == TokenKind.ThreadLocal, k == TokenKind.Var, start_sp)?;
        return pushStmt(p, Stmt{ Var: vid });
    }
    if (k == TokenKind.While) {
        const wid = parseWhileStmt(p)?;
        return pushStmt(p, Stmt{ While: wid });
    }
    if (k == TokenKind.For) {
        const fid = parseForStmt(p)?;
        return pushStmt(p, Stmt{ For: fid });
    }
    if (k == TokenKind.If) {
        const iid = parseIfStmt(p)?;
        return pushStmt(p, Stmt{ If: iid });
    }
    if (k == TokenKind.Switch or k == TokenKind.Match) {
        if (isMatchExprAtCurrent(p)) {
            * = p.bump()?;
            const mid = parseMatchExpr(p)?;
            if (p.check(TokenKind.Semicolon)) {
                * = p.bump()?;
            }
            const eid = pushExpr(p, Expr{ Match: mid })?;
            return pushStmt(p, Stmt{ Expr: eid });
        }
        const expr = parseExpr(p)?;
        if (p.check(TokenKind.Semicolon)) {
            * = p.bump()?;
        }
        return pushStmt(p, Stmt{ Expr: expr });
    }
    if (k == TokenKind.Return) {
        const ret = parseReturnStmt(p)?;
        return pushStmt(p, Stmt{ Return: ret });
    }
    if (k == TokenKind.Break) {
        const br_tok = p.bump()?;
        if (p.check(TokenKind.Colon)) {
            * = p.bump()?; // ':'
            const label = p.parseIdent()?;
            let val: ExprId = NO_NODE;
            if (!p.check(TokenKind.Semicolon) and !p.check(TokenKind.RBrace) and !p.isAtEnd()) {
                val = parseExpr(p)?;
            }
            if (p.check(TokenKind.Semicolon)) {
                * = p.bump()?;
            }
            const lbid = p.pool.pushLabeledBreak(LabeledBreakExpr{
                span: Span.new(br_tok.span.start, p.peekSpan().start),
                label: label,
                value: val,
            }) catch return ParseError.OutOfMemory;
            const eid = pushExpr(p, Expr{ LabeledBreak: lbid })?;
            return pushStmt(p, Stmt{ Expr: eid });
        }
        if (!p.check(TokenKind.Semicolon) and !p.check(TokenKind.RBrace) and !p.isAtEnd()) {
            const val = parseExpr(p)?;
            if (p.check(TokenKind.Semicolon)) {
                * = p.bump()?;
            }
            const eid = pushExpr(p, Expr{
                Break: SpanOptExpr{
                    span: Span.new(br_tok.span.start, p.peekSpan().start),
                    value: val,
                },
            })?;
            return pushStmt(p, Stmt{ Expr: eid });
        }
        if (p.check(TokenKind.Semicolon)) {
            * = p.bump()?;
        }
        return pushStmt(p, Stmt.Break);
    }
    if (k == TokenKind.Continue) {
        const c_tok = p.bump()?;
        if (p.check(TokenKind.Colon)) {
            * = p.bump()?; // ':'
            const label = p.parseIdent()?;
            if (p.check(TokenKind.Semicolon)) {
                * = p.bump()?;
            }
            const lcid = p.pool.pushLabeledContinue(LabeledContinueExpr{
                span: Span.new(c_tok.span.start, p.peekSpan().start),
                label: label,
            }) catch return ParseError.OutOfMemory;
            const eid = pushExpr(p, Expr{ LabeledContinue: lcid })?;
            return pushStmt(p, Stmt{ Expr: eid });
        }
        if (p.check(TokenKind.Semicolon)) {
            * = p.bump()?;
        }
        return pushStmt(p, Stmt.Continue);
    }
    if (k == TokenKind.Try) {
        return parseTryStmt(p);
    }
    if (k == TokenKind.Defer) {
        * = p.bump()?;
        const inner = parseStmt(p)?;
        return pushStmt(p, Stmt{ Defer: inner });
    }
    if (k == TokenKind.ErrDefer) {
        * = p.bump()?;
        const inner = parseStmt(p)?;
        return pushStmt(p, Stmt{ ErrDefer: inner });
    }
    if (k == TokenKind.Bang) {
        if (p.checkAt(1, TokenKind.LBrace)) {
            * = p.bump()?;
            const blk = parseBlock(p)?;
            return pushStmt(p, Stmt{ ComptimeBlock: blk });
        }
        const expr = parseExpr(p)?;
        if (p.check(TokenKind.Semicolon)) {
            * = p.bump()?;
        }
        return pushStmt(p, Stmt{ Expr: expr });
    }
    if (k == TokenKind.At) {
        return parseAtStmt(p);
    }
    if (k == TokenKind.Unsafe) {
        * = p.bump()?;
        const blk = parseBlock(p)?;
        return pushStmt(p, Stmt{ UnsafeBlock: blk });
    }
    if (k == TokenKind.Arena) {
        if (p.checkAt(1, TokenKind.LBrace)) {
            * = p.bump()?;
            const blk = parseBlock(p)?;
            return pushStmt(p, Stmt{ ArenaBlock: blk });
        }
        const expr = parseExpr(p)?;
        if (p.check(TokenKind.Semicolon)) {
            * = p.bump()?;
        }
        return pushStmt(p, Stmt{ Expr: expr });
    }
    if (k == TokenKind.Fuzz) {
        const fid = parseFuzzStmt(p)?;
        return pushStmt(p, Stmt{ Fuzz: fid });
    }
    if (k == TokenKind.LBrace) {
        const blk = parseBlock(p)?;
        return pushStmt(p, Stmt{ Block: blk });
    }
    if (k == TokenKind.ZigEscape) {
        const z_tok = p.bump()?;
        const raw_ref = p.consumeRawBracedBlock()?;
        const trimmed = trimAsciiSlice(p.pool.strSlice(p.source, raw_ref));
        const code_ref = p.internSlice(trimmed)?;
        const eid = pushExpr(p, Expr{
            Zig: ZigEscapeExpr{
                span: Span.new(z_tok.span.start, p.prev_token_end),
                code: code_ref,
            },
        })?;
        return pushStmt(p, Stmt{ Expr: eid });
    }

    const expr = parseExpr(p)?;
    if (p.check(TokenKind.Semicolon)) {
        * = p.bump()?;
    }
    return pushStmt(p, Stmt{ Expr: expr });
}

fn parseTryStmt(p: *Parser): ParseError!StmtId {
    if (!p.checkAt(1, TokenKind.LBrace)) {
        const expr = parseExpr(p)?;
        if (p.check(TokenKind.Semicolon)) {
            * = p.bump()?;
        }
        return pushStmt(p, Stmt{ Expr: expr });
    }
    const start_span = p.expect(TokenKind.Try)?;
    const try_block = parseBlock(p)?;
    let err_ident: Ident? = null;
    let is_err_mut = false;
    let catch_body: StmtId = NO_NODE;
    if (p.check(TokenKind.Catch)) {
        * = p.bump()?;
        if (p.check(TokenKind.LParen)) {
            * = p.bump()?;
            if (p.check(TokenKind.Mut)) {
                * = p.bump()?;
                is_err_mut = true;
            }
            err_ident = p.parseIdent()?;
            * = p.expect(TokenKind.RParen)?;
        } else if (p.check(TokenKind.Pipe)) {
            * = p.bump()?;
            if (p.check(TokenKind.Star) or p.check(TokenKind.Mut)) {
                * = p.bump()?;
                is_err_mut = true;
            }
            err_ident = p.parseIdent()?;
            * = p.expect(TokenKind.Pipe)?;
        } else if (!p.check(TokenKind.LBrace)) {
            const snap = p.save();
            p.suppress_errors = true;
            let is_binding = false;
            if (p.check(TokenKind.Mut)) {
                * = p.bump() catch { p.restore(snap); return ParseError.SyntaxError; };
                is_err_mut = true;
                is_binding = true;
            }
            const ek = p.peekKind();
            if (ek == TokenKind.Ident or ek == TokenKind.ErrorKw or ek == TokenKind.Auto) {
                const id_opt: Ident? = p.parseIdent() catch null;
                if (id := id_opt) {
                    if (p.check(TokenKind.FatArrow)) {
                        * = p.bump() catch { p.restore(snap); return ParseError.SyntaxError; };
                        err_ident = id;
                        is_binding = true;
                    } else if (is_err_mut) {
                        err_ident = id;
                    }
                }
            }
            if (is_binding) {
                p.suppress_errors = snap.suppress_errors;
            } else {
                p.restore(snap);
                is_err_mut = false;
            }
        }
        catch_body = parseStmt(p)?;
    }
    const tcid = p.pool.pushTryCatch(TryCatchStmt{
        span: Span.new(start_span.start, p.peekSpan().end),
        try_block: try_block,
        err_ident: err_ident,
        is_err_mut: is_err_mut,
        catch_body: catch_body,
    }) catch return ParseError.OutOfMemory;
    return pushStmt(p, Stmt{ TryCatch: tcid });
}

fn parseAtStmt(p: *Parser): ParseError!StmtId {
    if (isKeywordIdent(p, 1, "tls") or isKeywordIdent(p, 1, "threadlocal")) {
        const vid = parseVarDecl(p, false, false, true, false, p.peekSpan())?;
        return pushStmt(p, Stmt{ Var: vid });
    }
    if (isKeywordIdent(p, 1, "comptime") and p.checkAt(2, TokenKind.LBrace)) {
        * = p.bump()?;
        * = p.bump()?;
        const blk = parseBlock(p)?;
        return pushStmt(p, Stmt{ ComptimeBlock: blk });
    }
    if (p.checkAt(1, TokenKind.LBrace)) {
        * = p.bump()?;
        const blk = parseBlock(p)?;
        return pushStmt(p, Stmt{ ComptimeBlock: blk });
    }
    if (p.checkAt(1, TokenKind.If) or isKeywordIdent(p, 1, "if")) {
        * = p.bump()?;
        const iid = parseIfStmtWithComptime(p, true)?;
        return pushStmt(p, Stmt{ If: iid });
    }
    if (p.checkAt(1, TokenKind.For) or isKeywordIdent(p, 1, "for")) {
        * = p.bump()?;
        const fid = parseForStmtFull(p, true, null)?;
        return pushStmt(p, Stmt{ For: fid });
    }

    // Lookahead past @meta attributes to check if a local var or local fn follows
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
    let has_extern = false;
    if (isKeywordIdent(p, 0, "extern")) {
        * = p.bump() catch {};
        has_extern = true;
    }
    const after_k = p.peekKind();
    const is_local_var = isVarDeclKw(after_k);
    const is_local_fn = (after_k == TokenKind.Fn or after_k == TokenKind.Async);
    p.restore(snap);

    if (is_local_var) {
        const start_sp = p.peekSpan();
        const meta_range = parseMetaItems(p)?;
        if (has_extern) {
            * = p.bump()?;
        }
        let is_tl = false;
        let is_c = false;
        const meta_ids = p.pool.getIdSlice(meta_range);
        let i: usize = 0;
        while (i < meta_ids.len) : (i += 1) {
            const mi = p.pool.getMetaItem(meta_ids[i]);
            const mname = p.pool.identText(p.source, mi.name);
            if (std.mem.eql(u8, mname, "tls") or std.mem.eql(u8, mname, "threadlocal")) {
                is_tl = true;
            } else if (std.mem.eql(u8, mname, "c")) {
                is_c = true;
            }
        }
        const nk = p.peekKind();
        const vid = parseVarDecl(p, nk == TokenKind.Const, false, is_tl or nk == TokenKind.ThreadLocal, nk == TokenKind.Var, start_sp)?;
        if (is_tl) {
            p.pool.var_decls.items[vid as usize].is_threadlocal = true;
        }
        if (has_extern) {
            p.pool.var_decls.items[vid as usize].is_extern = true;
            p.pool.var_decls.items[vid as usize].is_c = true;
        } else if (is_c) {
            p.pool.var_decls.items[vid as usize].is_c = true;
        }
        return pushStmt(p, Stmt{ Var: vid });
    }

    if (is_local_fn) {
        const start_sp = p.peekSpan();
        const meta_range = parseMetaItems(p)?;
        let is_async = false;
        if (p.check(TokenKind.Async)) {
            * = p.bump()?;
            is_async = true;
        }
        const fn_id = parseFunction(p, false, is_async, false, false, meta_range, start_sp)?;
        return pushStmt(p, Stmt{ Func: fn_id });
    }

    const expr = parseExpr(p)?;
    if (p.check(TokenKind.Semicolon)) {
        * = p.bump()?;
    }
    return pushStmt(p, Stmt{ Expr: expr });
}

pub fn parseVarDecl(
    p: *Parser,
    is_const: bool,
    is_pub: bool,
    is_threadlocal_in: bool,
    is_var: bool,
    start_span: Span,
): ParseError!VarDeclId {
    const start = start_span.start;
    let is_comptime = false;
    if (isKeywordIdent(p, 0, "comptime")) {
        const nk = p.peekKindAt(1);
        if (nk == TokenKind.Let or nk == TokenKind.Var or nk == TokenKind.Const) {
            * = p.bump()?;
            is_comptime = true;
        }
    }
    let is_threadlocal = is_threadlocal_in;
    if (p.check(TokenKind.ThreadLocal)) {
        const nk = p.peekKindAt(1);
        if (nk == TokenKind.Let or nk == TokenKind.Const or nk == TokenKind.Var) {
            * = p.bump()?;
            is_threadlocal = true;
        }
    } else if (p.check(TokenKind.At) and (isKeywordIdent(p, 1, "tls") or isKeywordIdent(p, 1, "threadlocal"))) {
        * = p.bump()?;
        * = p.bump()?;
        is_threadlocal = true;
    }

    let kind = if (is_const) VarDeclKind.Const else VarDeclKind.Let;
    if (p.check(TokenKind.Let)) {
        * = p.bump()?;
        kind = VarDeclKind.Let;
    } else if (p.check(TokenKind.Const)) {
        * = p.bump()?;
        kind = VarDeclKind.Const;
    } else if (p.check(TokenKind.Var)) {
        const kw_tok = p.bump()?;
        p.pushDiag(
            "E0103",
            "abolished keyword 'var' in variable declaration",
            kw_tok.span,
            "'var' is Zig/JS legacy syntax and is abolished in CP.",
            "in CP, use 'let' for mutable local variables and 'const' for immutable bindings.",
            "replace 'var' with 'let'",
        )?;
        kind = VarDeclKind.Let;
    } else if (is_var) {
        p.pushDiag(
            "E0103",
            "abolished keyword 'var' in variable declaration",
            start_span,
            "'var' is Zig/JS legacy syntax and is abolished in CP.",
            "in CP, use 'let' for mutable local variables and 'const' for immutable bindings.",
            "replace 'var' with 'let'",
        )?;
        kind = VarDeclKind.Let;
    }

    if (p.check(TokenKind.Mut)) {
        const m_tok = p.bump()?;
        p.pushDiag(
            "E0104",
            "abolished keyword 'mut' in variable declaration",
            m_tok.span,
            "'let mut' is Rust legacy syntax; 'let' in CP is already mutable by default.",
            "use 'let x = ...' for mutable variables and 'const x = ...' for immutable variables.",
            "remove 'mut'",
        )?;
    }

    const pat = parsePattern(p)?;
    const pat_node = p.pool.getPattern(pat);
    switch (pat_node) {
        .Ident id => {
            if (std.mem.eql(u8, p.pool.identText(p.source, id), "_")) {
                p.pushDiag(
                    "E0120",
                    "cannot use '_' to discard values; '_' is reserved for the current instance receiver",
                    id.span,
                    "in CP, '_' exclusively represents the current struct/class/enum instance ('self'/'this'). Using '_' as a discard target causes ambiguity.",
                    "use '* = expr;' or 'let * = expr;' to discard expression results.",
                    "replace 'let _ = ...;' with '* = ...;'",
                )?;
            }
        },
        else => {},
    }

    let ty: TypeId = NO_NODE;
    if (p.check(TokenKind.Colon)) {
        * = p.bump()?;
        ty = parseType(p)?;
    }
    let init_expr: ExprId = NO_NODE;
    if (p.check(TokenKind.Assign)) {
        * = p.bump()?;
        init_expr = parseExpr(p)?;
    } else {
        init_expr = pushExpr(p, Expr{ Lit: Lit.Undefined })?;
    }
    if (p.check(TokenKind.Semicolon)) {
        * = p.bump()?;
    }
    const end = p.peekSpan().end;

    if (ty != NO_NODE) {
        const ty_node = p.pool.getType(ty);
        const is_auto_or_any = switch (ty_node) {
            .Auto, .Any => true,
            else => false,
        };
        if (is_auto_or_any and init_expr != NO_NODE) {
            const init_node = p.pool.getExpr(init_expr);
            const is_undef = switch (init_node) {
                .Lit l => switch (l) {
                    .Undefined => true,
                    else => false,
                },
                .Ident id => std.mem.eql(u8, p.pool.identText(p.source, id), "undefined"),
                else => false,
            };
            if (is_undef) {
                p.pushDiag(
                    "E0212",
                    "cannot infer type 'auto' from 'undefined'; explicit concrete type is required",
                    Span.new(start, end),
                    "'auto' requires a concrete initializer expression for type inference, but 'undefined' carries no type information and would lower to invalid Zig 'anytype'.",
                    "annotate the variable with an explicit concrete type, e.g. 'let x: u32 = undefined;'.",
                    "replace 'auto' with a concrete type",
                )?;
            }
        }
    }

    return p.pool.pushVarDecl(VarDecl{
        span: Span.new(start, end),
        kind: kind,
        pat: pat,
        ty: ty,
        init_expr: init_expr,
        is_threadlocal: is_threadlocal,
        is_pub: is_pub,
        is_comptime: is_comptime,
    }) catch return ParseError.OutOfMemory;
}

pub fn parseBlock(p: *Parser): ParseError!BlockStmt {
    const lbrace = p.expect(TokenKind.LBrace)?;
    let body = ManagedVec<u32>.init(p.alloc);
    while (!p.check(TokenKind.RBrace) and !p.isAtEnd()) {
        const start_pos = p.pos;
        const sid: StmtId = parseStmt(p) catch |e| blk: {
            if (e == ParseError.OutOfMemory or e == ParseError.LimitExceeded) {
                return e;
            }
            p.recoverStmt();
            if (!p.isAtEnd() and p.pos == start_pos) {
                * = p.bump() catch {};
            }
            break :blk NO_NODE;
        };
        if (sid != NO_NODE) {
            body.push(sid) catch return ParseError.OutOfMemory;
        }
    }
    const rbrace = p.expect(TokenKind.RBrace)?;
    const range = p.pool.pushIdList(body.asSlice()) catch return ParseError.OutOfMemory;
    return BlockStmt{
        span: Span.new(lbrace.start, rbrace.end),
        body: range,
    };
}

fn parseReturnStmt(p: *Parser): ParseError!ReturnStmt {
    const span = p.expect(TokenKind.Return)?;
    let arg: ExprId = NO_NODE;
    const nk = p.peekKind();
    let has_arg = false;
    if (nk != TokenKind.Semicolon and nk != TokenKind.RBrace and nk != TokenKind.RParen and nk != TokenKind.Eof) {
        const next_start = p.peekSpan().start;
        if (next_start >= span.end and std.mem.indexOfScalar(u8, Span.new(span.end, next_start).slice(p.source), '\n') != null) {
            has_arg = false;
        } else {
            has_arg = true;
        }
    }
    if (has_arg) {
        arg = parseExpr(p)?;
    }
    if (p.check(TokenKind.Semicolon)) {
        * = p.bump()?;
    }
    return ReturnStmt{
        span: Span.new(span.start, p.peekSpan().end),
        arg: arg,
    };
}

pub fn parseMatchExpr(p: *Parser): ParseError!MatchExprId {
    const start = p.peekSpan().start;
    const disc = parseExpr(p)?;
    * = p.expect(TokenKind.LBrace)?;
    let arms = ManagedVec<u32>.init(p.alloc);
    while (!p.check(TokenKind.RBrace) and !p.isAtEnd()) {
        let is_inline = false;
        if (isKeywordIdent(p, 0, "inline")) {
            * = p.bump()?;
            is_inline = true;
        }
        p.in_switch_arm += 1;
        const pat = parsePattern(p) catch |e| {
            p.in_switch_arm -= 1;
            return e;
        };
        p.in_switch_arm -= 1;

        let pre_capture: Ident? = null;
        let pre_is_ptr = false;
        if (p.check(TokenKind.Star) and p.checkAt(1, TokenKind.Ident)) {
            * = p.bump()?;
            pre_capture = p.parseIdent()?;
            pre_is_ptr = true;
        }

        let guard: ExprId = NO_NODE;
        if (p.check(TokenKind.If)) {
            * = p.bump()?;
            const prev_guard = p.in_match_guard;
            p.in_match_guard = true;
            guard = parseExpr(p) catch |e| {
                p.in_match_guard = prev_guard;
                return e;
            };
            p.in_match_guard = prev_guard;
        }

        * = p.expect(TokenKind.FatArrow)?;
        let capture = pre_capture;
        let is_capture_ptr = pre_is_ptr;
        if (capture == null and p.check(TokenKind.Pipe)) {
            * = p.bump()?;
            if (p.check(TokenKind.Star) or p.check(TokenKind.Mut)) {
                * = p.bump()?;
                is_capture_ptr = true;
            }
            capture = p.parseIdent()?;
            * = p.expect(TokenKind.Pipe)?;
        }

        let body: StmtId = NO_NODE;
        if (p.check(TokenKind.LBrace)) {
            const blk = parseBlock(p)?;
            body = pushStmt(p, Stmt{ Block: blk })?;
        } else if (p.check(TokenKind.Return)) {
            const ret = parseReturnStmt(p)?;
            body = pushStmt(p, Stmt{ Return: ret })?;
        } else {
            const e = parseExpr(p)?;
            body = pushStmt(p, Stmt{ Expr: e })?;
        }

        if (p.check(TokenKind.Comma) or p.check(TokenKind.Semicolon)) {
            * = p.bump()?;
        }

        const aid = p.pool.pushMatchArm(MatchArm{
            span: Span.empty(),
            pat: pat,
            guard: guard,
            body: body,
            is_inline: is_inline,
            capture: capture,
            is_capture_ptr: is_capture_ptr,
        }) catch return ParseError.OutOfMemory;
        arms.push(aid) catch return ParseError.OutOfMemory;
    }
    const rbrace_sp = p.expect(TokenKind.RBrace)?;
    const end = rbrace_sp.end;
    const arm_range = p.pool.pushIdList(arms.asSlice()) catch return ParseError.OutOfMemory;
    return p.pool.pushMatchExpr(MatchExpr{
        span: Span.new(start, end),
        disc: disc,
        arms: arm_range,
    }) catch return ParseError.OutOfMemory;
}

pub fn parseWhileStmt(p: *Parser): ParseError!WhileStmtId {
    return parseWhileStmtFull(p, null, false);
}

fn parseWhileStmtFull(p: *Parser, label: Ident?, is_inline: bool): ParseError!WhileStmtId {
    const while_sp = p.expect(TokenKind.While)?;
    return parseWhileStmtAfterKwFull(p, while_sp.start, label, is_inline);
}

pub fn parseWhileStmtAfterKw(p: *Parser, start: u32): ParseError!WhileStmtId {
    return parseWhileStmtAfterKwFull(p, start, null, false);
}

fn parseWhileStmtAfterKwFull(p: *Parser, start: u32, label: Ident?, is_inline: bool): ParseError!WhileStmtId {
    if (!p.check(TokenKind.LParen)) {
        p.pushDiag(
            "E0101",
            "'while' condition requires parentheses",
            p.peekSpan(),
            "in CP, while loops require parentheses around the condition.",
            "wrap the condition in parentheses: while (condition) { ... }",
            "wrap the condition in parentheses: while (condition) { ... }",
        )?;
        return ParseError.SyntaxError;
    }
    * = p.expect(TokenKind.LParen)?;
    const cond_start = p.peekSpan().start;
    let capture: Ident? = null;
    let is_ptr_capture = false;

    if (p.check(TokenKind.Let) or p.check(TokenKind.Const)) {
        const kw_tok = p.bump()?;
        const kw_str = if (kw_tok.kind == TokenKind.Const) "const" else "let";
        if (p.check(TokenKind.Star) or p.check(TokenKind.Mut)) {
            * = p.bump()?;
            is_ptr_capture = true;
        }
        const cap_id = p.parseIdent()?;
        let assign_span = Span.empty();
        if (p.check(TokenKind.ColonAssign)) {
            const ca_tok = p.bump()?;
            assign_span = ca_tok.span;
        } else {
            assign_span = p.expect(TokenKind.Assign)?;
        }
        const cap_txt = p.pool.identText(p.source, cap_id);
        let rep = OwnedBytes.init(p.alloc);
        if (is_ptr_capture) rep.appendByte('*') catch return ParseError.OutOfMemory;
        rep.appendSlice(cap_txt) catch return ParseError.OutOfMemory;
        rep.appendSlice(" :=") catch return ParseError.OutOfMemory;
        let msg = OwnedBytes.init(p.alloc);
        msg.appendByte('\'') catch return ParseError.OutOfMemory;
        msg.appendSlice(kw_str) catch return ParseError.OutOfMemory;
        msg.appendSlice("' is not used in 'while' optional/iterator unwrapping; use ':='") catch return ParseError.OutOfMemory;
        let sugg = OwnedBytes.init(p.alloc);
        sugg.appendSlice("replace '") catch return ParseError.OutOfMemory;
        sugg.appendSlice(kw_str) catch return ParseError.OutOfMemory;
        sugg.appendByte(' ') catch return ParseError.OutOfMemory;
        sugg.appendSlice(cap_txt) catch return ParseError.OutOfMemory;
        sugg.appendSlice(" =' with '") catch return ParseError.OutOfMemory;
        sugg.appendSlice(rep.asSlice()) catch return ParseError.OutOfMemory;
        sugg.appendByte('\'') catch return ParseError.OutOfMemory;
        pushDiagWithEdit(
            p,
            "E0126",
            msg.asSlice(),
            Span.new(kw_tok.span.start, assign_span.end),
            "in CP, conditional optional/iterator unwrapping uses Walrus ':=' syntax without 'let' or 'const'.",
            "use 'while (v := expr)' for value capture or 'while (*v := expr)' for pointer/mutable capture.",
            sugg.asSlice(),
            true,
            kw_tok.span.start,
            assign_span.end,
            rep.asSlice(),
        )?;
        capture = cap_id;
    } else if ((p.check(TokenKind.Star) or p.check(TokenKind.Mut)) and p.isIdentToken(p.peekKindAt(1)) and p.checkAt(2, TokenKind.ColonAssign)) {
        * = p.bump()?;
        is_ptr_capture = true;
        capture = p.parseIdent()?;
        * = p.expect(TokenKind.ColonAssign)?;
    } else if (p.isIdentToken(p.peekKind()) and p.checkAt(1, TokenKind.ColonAssign)) {
        capture = p.parseIdent()?;
        * = p.expect(TokenKind.ColonAssign)?;
    }

    const cond = parseExpr(p)?;
    const rparen_span = p.expect(TokenKind.RParen)?;

    let continue_expr: ExprId = NO_NODE;
    if (p.check(TokenKind.Colon)) {
        * = p.bump()?;
        if (p.check(TokenKind.LParen)) {
            * = p.bump()?;
            continue_expr = parseExpr(p)?;
            * = p.expect(TokenKind.RParen)?;
        } else {
            continue_expr = parseExpr(p)?;
        }
    }

    if (p.check(TokenKind.Pipe)) {
        const pipe_tok = p.bump()?;
        const pipe_start = pipe_tok.span;
        if (p.check(TokenKind.Star)) {
            * = p.bump()?;
            is_ptr_capture = true;
        }
        const cap_id = p.parseIdent()?;
        const pipe_end = p.expect(TokenKind.Pipe)?;
        const cap_txt = p.pool.identText(p.source, cap_id);
        let sugg = OwnedBytes.init(p.alloc);
        sugg.appendSlice("use 'while (") catch return ParseError.OutOfMemory;
        if (is_ptr_capture) sugg.appendByte('*') catch return ParseError.OutOfMemory;
        sugg.appendSlice(cap_txt) catch return ParseError.OutOfMemory;
        sugg.appendSlice(" := expr) { ... }'") catch return ParseError.OutOfMemory;
        let rep = OwnedBytes.init(p.alloc);
        const has_edit = (continue_expr == NO_NODE and rparen_span.start >= cond_start);
        if (has_edit) {
            const cond_text = trimAsciiSlice(Span.new(cond_start, rparen_span.start).slice(p.source));
            if (is_ptr_capture) rep.appendByte('*') catch return ParseError.OutOfMemory;
            rep.appendSlice(cap_txt) catch return ParseError.OutOfMemory;
            rep.appendSlice(" := ") catch return ParseError.OutOfMemory;
            rep.appendSlice(cond_text) catch return ParseError.OutOfMemory;
            rep.appendByte(')') catch return ParseError.OutOfMemory;
        }
        pushDiagWithEdit(
            p,
            "E0118",
            "Zig-style '|capture|' syntax is abolished in 'while' statement",
            Span.new(pipe_start.start, pipe_end.end),
            "trailing '|v|' capture after parentheses is Zig syntax and is abolished in CP.",
            "in CP, optional/iterator unwrapping uses ':=' inside parentheses.",
            sugg.asSlice(),
            has_edit,
            cond_start,
            pipe_end.end,
            rep.asSlice(),
        )?;
        capture = cap_id;
    }

    if (continue_expr == NO_NODE and p.check(TokenKind.Colon)) {
        * = p.bump()?;
        if (p.check(TokenKind.LParen)) {
            * = p.bump()?;
            continue_expr = parseExpr(p)?;
            * = p.expect(TokenKind.RParen)?;
        } else {
            continue_expr = parseExpr(p)?;
        }
    }

    const body = parseStmt(p)?;
    return p.pool.pushWhileStmt(WhileStmt{
        span: Span.new(start, 0),
        cond: cond,
        body: body,
        capture: capture,
        is_ptr_capture: is_ptr_capture,
        label: label,
        continue_expr: continue_expr,
        is_inline: is_inline,
    }) catch return ParseError.OutOfMemory;
}

pub fn parseForStmt(p: *Parser): ParseError!ForStmtId {
    return parseForStmtFull(p, false, null);
}

fn parseForStmtFull(p: *Parser, is_comptime: bool, label: Ident?): ParseError!ForStmtId {
    let start: u32 = 0;
    if (p.check(TokenKind.For) or isKeywordIdent(p, 0, "for")) {
        const for_tok = p.bump()?;
        start = for_tok.span.start;
    } else {
        const for_sp = p.expect(TokenKind.For)?;
        start = for_sp.start;
    }
    if (!p.check(TokenKind.LParen)) {
        p.pushDiag(
            "E0101",
            "'for' loop statement requires parentheses",
            p.peekSpan(),
            "'for' loop header is missing enclosing parentheses: 'for (...)'.",
            "in CP, control flow statements ('if', 'while', 'for') must be enclosed in parentheses to eliminate ambiguity with struct literal syntax and maintain syntax consistency.",
            "wrap the loop header in parentheses: for (item of collection) { ... }",
        )?;
        return ParseError.SyntaxError;
    }
    * = p.expect(TokenKind.LParen)?;

    // Check Zig-style: for (collection) |capture|
    let is_zig_style = false;
    {
        const snap = p.save();
        p.suppress_errors = true;
        let depth: i32 = 0;
        let found_of_or_in = false;
        let has_pipe_after = false;
        while (!p.isAtEnd()) {
            const tk = p.peekKind();
            if (tk == TokenKind.LParen) {
                depth += 1;
            } else if (tk == TokenKind.RParen) {
                if (depth == 0) {
                    * = p.bump() catch break;
                    if (p.check(TokenKind.Pipe)) {
                        has_pipe_after = true;
                    }
                    break;
                }
                depth -= 1;
            } else if ((tk == TokenKind.Of or tk == TokenKind.In) and depth == 0) {
                found_of_or_in = true;
                break;
            }
            * = p.bump() catch break;
        }
        p.restore(snap);
        is_zig_style = (!found_of_or_in and has_pipe_after);
    }

    if (is_zig_style) {
        const header_start = p.peekSpan().start;
        let depth: i32 = 0;
        while (!p.isAtEnd()) {
            const tk = p.peekKind();
            if (tk == TokenKind.LParen) {
                depth += 1;
            } else if (tk == TokenKind.RParen) {
                if (depth == 0) break;
                depth -= 1;
            }
            * = p.bump()?;
        }
        const header_end = p.peekSpan().start;
        const raw_header_slice = trimAsciiSlice(Span.new(header_start, header_end).slice(p.source));
        const raw_header_ref = p.internSlice(raw_header_slice)?;
        * = p.expect(TokenKind.RParen)?;
        * = p.expect(TokenKind.Pipe)?;
        const pat_start = p.peekSpan().start;
        while (!p.isAtEnd() and !p.check(TokenKind.Pipe)) {
            * = p.bump()?;
        }
        const pat_end = p.peekSpan().start;
        const raw_pat_slice = trimAsciiSlice(Span.new(pat_start, pat_end).slice(p.source));
        const raw_pat_ref = p.internSlice(raw_pat_slice)?;
        const pipe_end = p.expect(TokenKind.Pipe)?;

        let sugg = OwnedBytes.init(p.alloc);
        sugg.appendSlice("use 'for (") catch return ParseError.OutOfMemory;
        sugg.appendSlice(raw_pat_slice) catch return ParseError.OutOfMemory;
        sugg.appendSlice(" of ") catch return ParseError.OutOfMemory;
        sugg.appendSlice(raw_header_slice) catch return ParseError.OutOfMemory;
        sugg.appendSlice(") { ... }'") catch return ParseError.OutOfMemory;

        const has_edit = (std.mem.indexOfScalar(u8, raw_header_slice, ',') == null and std.mem.indexOfScalar(u8, raw_pat_slice, ',') == null);
        let rep = OwnedBytes.init(p.alloc);
        if (has_edit) {
            rep.appendSlice(raw_pat_slice) catch return ParseError.OutOfMemory;
            rep.appendSlice(" of ") catch return ParseError.OutOfMemory;
            rep.appendSlice(raw_header_slice) catch return ParseError.OutOfMemory;
            rep.appendByte(')') catch return ParseError.OutOfMemory;
        }
        pushDiagWithEdit(
            p,
            "E0118",
            "Zig-style 'for (collection) |item|' syntax is abolished in CP",
            Span.new(start, pipe_end.end),
            "trailing '|item|' capture is Zig syntax and is abolished in CP.",
            "in CP, 'for' loops use TypeScript-style 'for (item of collection)' inside parentheses.",
            sugg.asSlice(),
            has_edit,
            header_start,
            pipe_end.end,
            rep.asSlice(),
        )?;

        const body = parseStmt(p)?;
        const pat_id = p.pool.pushPattern(Pattern{
            Ident: Ident.new(Span.new(pat_start, pat_end), raw_pat_ref),
        }) catch return ParseError.OutOfMemory;
        const expr_id = pushExpr(p, Expr{
            Ident: Ident.new(Span.new(header_start, header_end), raw_header_ref),
        })?;
        return p.pool.pushForStmt(ForStmt{
            span: Span.new(start, 0),
            mode: IterMode.Borrow,
            pat: pat_id,
            expr: expr_id,
            body: body,
            is_comptime: is_comptime,
            label: label,
            raw_header: raw_header_ref,
        }) catch return ParseError.OutOfMemory;
    }

    if (p.check(TokenKind.Let) or p.check(TokenKind.Const)) {
        * = p.bump()?;
    }
    let mode = IterMode.Borrow;
    if (p.check(TokenKind.Star)) {
        * = p.bump()?;
        mode = IterMode.MutBorrow;
    } else if (p.check(TokenKind.Ampersand)) {
        * = p.bump()?;
        if (p.check(TokenKind.Mut)) {
            * = p.bump()?;
            mode = IterMode.MutBorrow;
        } else {
            mode = IterMode.Borrow;
        }
    } else if (p.check(TokenKind.Move)) {
        * = p.bump()?;
        mode = IterMode.Move;
    }

    let pat = parsePattern(p)?;
    if (p.check(TokenKind.Comma)) {
        let pats = ManagedVec<u32>.init(p.alloc);
        pats.push(pat) catch return ParseError.OutOfMemory;
        while (p.check(TokenKind.Comma)) {
            * = p.bump()?;
            if (p.check(TokenKind.Of) or p.check(TokenKind.In) or p.check(TokenKind.RParen)) break;
            const next_p = parsePattern(p)?;
            pats.push(next_p) catch return ParseError.OutOfMemory;
        }
        const prange = p.pool.pushIdList(pats.asSlice()) catch return ParseError.OutOfMemory;
        pat = p.pool.pushPattern(Pattern{ Tuple: prange }) catch return ParseError.OutOfMemory;
    }

    if (p.check(TokenKind.Of) or p.check(TokenKind.In)) {
        * = p.bump()?;
    } else {
        p.emitGeneric("Expected 'of' in for loop, e.g. 'for (x of list)'", p.peekSpan())?;
        return ParseError.SyntaxError;
    }

    let expr = parseExpr(p)?;
    if (p.check(TokenKind.DotDot) or p.check(TokenKind.DotDotEq)) {
        const op_tok = p.bump()?;
        const inclusive = (op_tok.kind == TokenKind.DotDotEq);
        const end_expr = parseExpr(p)?;
        const sp = Span.new(p.pool.exprSpan(expr).start, p.pool.exprSpan(end_expr).end);
        expr = pushExpr(p, Expr{
            Range: RangeExpr{ span: sp, start: expr, end: end_expr, inclusive: inclusive },
        })?;
    }
    if (p.check(TokenKind.Comma)) {
        let exprs = ManagedVec<u32>.init(p.alloc);
        exprs.push(expr) catch return ParseError.OutOfMemory;
        while (p.check(TokenKind.Comma)) {
            * = p.bump()?;
            if (p.check(TokenKind.RParen)) break;
            let next_e = parseExpr(p)?;
            if (p.check(TokenKind.DotDot) or p.check(TokenKind.DotDotEq)) {
                const op_tok = p.bump()?;
                const inclusive = (op_tok.kind == TokenKind.DotDotEq);
                const end_e = parseExpr(p)?;
                const sp = Span.new(p.pool.exprSpan(next_e).start, p.pool.exprSpan(end_e).end);
                next_e = pushExpr(p, Expr{
                    Range: RangeExpr{ span: sp, start: next_e, end: end_e, inclusive: inclusive },
                })?;
            }
            exprs.push(next_e) catch return ParseError.OutOfMemory;
        }
        const erange = p.pool.pushIdList(exprs.asSlice()) catch return ParseError.OutOfMemory;
        expr = pushExpr(p, Expr{ Array: erange })?;
    }
    * = p.expect(TokenKind.RParen)?;
    const body = parseStmt(p)?;
    return p.pool.pushForStmt(ForStmt{
        span: Span.new(start, 0),
        mode: mode,
        pat: pat,
        expr: expr,
        body: body,
        is_comptime: is_comptime,
        label: label,
        raw_header: null,
    }) catch return ParseError.OutOfMemory;
}

pub fn parseIfStmt(p: *Parser): ParseError!IfStmtId {
    return parseIfStmtWithComptime(p, false);
}

fn parseIfStmtWithComptime(p: *Parser, is_comptime_in: bool): ParseError!IfStmtId {
    let is_comptime = is_comptime_in;
    let start: u32 = 0;
    if (p.check(TokenKind.If) or isKeywordIdent(p, 0, "if")) {
        const if_tok = p.bump()?;
        start = if_tok.span.start;
    } else {
        const if_sp = p.expect(TokenKind.If)?;
        start = if_sp.start;
    }
    let capture: Ident? = null;
    let is_ptr_capture = false;
    let has_cond_range = false;
    let cond_range_start: u32 = 0;
    let cond_range_end: u32 = 0;

    if (!p.check(TokenKind.LParen)) {
        p.pushDiag(
            "E0101",
            "'if' condition requires parentheses",
            p.peekSpan(),
            "in CP, control flow conditions must be enclosed in parentheses to avoid ambiguity with struct literals.",
            "wrap the condition in parentheses: if (condition) { ... }",
            "wrap the condition in parentheses: if (condition) { ... }",
        )?;
        return ParseError.SyntaxError;
    }

    * = p.bump()?; // '('
    const cond_start = p.peekSpan().start;
    if (isKeywordIdent(p, 0, "comptime")) {
        * = p.bump()?;
        is_comptime = true;
    }
    if (p.check(TokenKind.Let) or p.check(TokenKind.Const)) {
        const kw_tok = p.bump()?;
        const kw_str = if (kw_tok.kind == TokenKind.Const) "const" else "let";
        if (p.check(TokenKind.Star) or p.check(TokenKind.Mut)) {
            * = p.bump()?;
            is_ptr_capture = true;
        }
        const cap_id = p.parseIdent()?;
        let assign_span = Span.empty();
        if (p.check(TokenKind.ColonAssign)) {
            const ca_tok = p.bump()?;
            assign_span = ca_tok.span;
        } else {
            assign_span = p.expect(TokenKind.Assign)?;
        }
        const cap_txt = p.pool.identText(p.source, cap_id);
        let rep = OwnedBytes.init(p.alloc);
        if (is_ptr_capture) rep.appendByte('*') catch return ParseError.OutOfMemory;
        rep.appendSlice(cap_txt) catch return ParseError.OutOfMemory;
        rep.appendSlice(" :=") catch return ParseError.OutOfMemory;
        let msg = OwnedBytes.init(p.alloc);
        msg.appendByte('\'') catch return ParseError.OutOfMemory;
        msg.appendSlice(kw_str) catch return ParseError.OutOfMemory;
        msg.appendSlice("' is not used in 'if' optional/error unwrapping; use ':='") catch return ParseError.OutOfMemory;
        let sugg = OwnedBytes.init(p.alloc);
        sugg.appendSlice("replace '") catch return ParseError.OutOfMemory;
        sugg.appendSlice(kw_str) catch return ParseError.OutOfMemory;
        sugg.appendByte(' ') catch return ParseError.OutOfMemory;
        sugg.appendSlice(cap_txt) catch return ParseError.OutOfMemory;
        sugg.appendSlice(" =' with '") catch return ParseError.OutOfMemory;
        sugg.appendSlice(rep.asSlice()) catch return ParseError.OutOfMemory;
        sugg.appendByte('\'') catch return ParseError.OutOfMemory;
        pushDiagWithEdit(
            p,
            "E0126",
            msg.asSlice(),
            Span.new(kw_tok.span.start, assign_span.end),
            "in CP, conditional optional/error unwrapping uses Walrus ':=' syntax without 'let' or 'const'.",
            "use 'if (v := opt)' for value capture or 'if (*v := opt)' for pointer/mutable capture.",
            sugg.asSlice(),
            true,
            kw_tok.span.start,
            assign_span.end,
            rep.asSlice(),
        )?;
        capture = cap_id;
    } else if ((p.check(TokenKind.Star) or p.check(TokenKind.Mut)) and p.isIdentToken(p.peekKindAt(1)) and p.checkAt(2, TokenKind.ColonAssign)) {
        * = p.bump()?;
        is_ptr_capture = true;
        capture = p.parseIdent()?;
        * = p.expect(TokenKind.ColonAssign)?;
    } else if (p.isIdentToken(p.peekKind()) and p.checkAt(1, TokenKind.ColonAssign)) {
        capture = p.parseIdent()?;
        * = p.expect(TokenKind.ColonAssign)?;
    }

    const cond = parseExpr(p)?;
    const rparen_span = p.expect(TokenKind.RParen)?;
    has_cond_range = true;
    cond_range_start = cond_start;
    cond_range_end = rparen_span.start;

    if (p.check(TokenKind.Pipe)) {
        const pipe_tok = p.bump()?;
        const pipe_start = pipe_tok.span;
        if (p.check(TokenKind.Star)) {
            * = p.bump()?;
            is_ptr_capture = true;
        }
        const cap_id = p.parseIdent()?;
        const pipe_end = p.expect(TokenKind.Pipe)?;
        const cap_txt = p.pool.identText(p.source, cap_id);
        let sugg = OwnedBytes.init(p.alloc);
        sugg.appendSlice("use 'if (") catch return ParseError.OutOfMemory;
        if (is_ptr_capture) sugg.appendByte('*') catch return ParseError.OutOfMemory;
        sugg.appendSlice(cap_txt) catch return ParseError.OutOfMemory;
        sugg.appendSlice(" := expr) { ... }'") catch return ParseError.OutOfMemory;
        let rep = OwnedBytes.init(p.alloc);
        const has_edit = (has_cond_range and cond_range_end >= cond_range_start);
        if (has_edit) {
            const cond_text = trimAsciiSlice(Span.new(cond_range_start, cond_range_end).slice(p.source));
            if (is_ptr_capture) rep.appendByte('*') catch return ParseError.OutOfMemory;
            rep.appendSlice(cap_txt) catch return ParseError.OutOfMemory;
            rep.appendSlice(" := ") catch return ParseError.OutOfMemory;
            rep.appendSlice(cond_text) catch return ParseError.OutOfMemory;
            rep.appendByte(')') catch return ParseError.OutOfMemory;
        }
        pushDiagWithEdit(
            p,
            "E0118",
            "Zig-style '|capture|' syntax is abolished in 'if' statement",
            Span.new(pipe_start.start, pipe_end.end),
            "trailing '|v|' capture after parentheses is Zig syntax and is abolished in CP.",
            "in CP, optional/error unwrapping uses ':=' inside parentheses.",
            sugg.asSlice(),
            has_edit,
            cond_range_start,
            pipe_end.end,
            rep.asSlice(),
        )?;
        capture = cap_id;
    }

    const cons = parseStmt(p)?;
    let alt: StmtId = NO_NODE;
    if (p.check(TokenKind.Else)) {
        * = p.bump()?;
        alt = parseStmt(p)?;
    } else if (p.check(TokenKind.At) and (p.checkAt(1, TokenKind.Else) or isKeywordIdent(p, 1, "else"))) {
        * = p.bump()?;
        * = p.bump()?;
        alt = parseStmt(p)?;
    }
    return p.pool.pushIfStmt(IfStmt{
        span: Span.new(start, 0),
        cond: cond,
        cons: cons,
        alt: alt,
        is_comptime: is_comptime,
        capture: capture,
        is_ptr_capture: is_ptr_capture,
    }) catch return ParseError.OutOfMemory;
}
