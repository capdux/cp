// cpc_cp/src/parser/primary_lit.cp
// Primary expression helpers: object/dict fields, arrow params, raw containers,
// template/regex literals, bracket/array/slice primaries, match/while exprs, `@` & ident primaries.
// Source parity: cpc/src/parser/primary.rs + stmt.rs.

import std from "std";
import { OwnedBytes, ManagedVec } from "cap:col";
import { Span, NO_NODE } from "../span.cp";
import { Token, TokenKind, isContextualIdent } from "../token.cp";
import { tokenize } from "../lexer.cp";
import {
    StrRef, IdRange, Ident,
    ExprId, TypeId, StmtId, MatchExprId, WhileStmtId,
    Expr, Lit, CallExpr, MatchExpr, MatchArm,
    ZigEscapeExpr, ArrayRepeatExpr, ObjectField,
    EnumInitExpr, EnumInitField, TemplateLit, BuiltinCall, CastExpr, IfExpr,
    LabeledBlockExpr, WhileExpr, InlineAsmExpr, ComptimeMapExpr,
    Stmt, ReturnStmt, WhileStmt, Pattern,
    TypeNode, ArraySize, FixedArrayType, BorrowTypeNode, TypeSpanExpr
} from "../ast.cp";
import { Parser, ParseError } from "./state.cp";
import { parseType, parseTypePrimary } from "./types.cp";
import { parsePattern } from "./pattern.cp";
import { parseBlock } from "./stmt.cp";
import { parseExpr, parseExprMinPrec } from "./expr.cp";
import {
    isUpperTypeLike, trimSlice, sourceSlice, hasNewlineBetween, exprRightSpan,
    poolifySubTokens, typeToStr, parseFnTypeSig, parseFnTypeSigBody,
    parsePtrQualifiers, applyPtrQualifiers, parsePostfixTypeModifiers
} from "./primary_util.cp";

// ============================================================================
// Delimited Helpers (Enum Init Fields, Expr Lists, Object Fields, Arrow Params)
// ============================================================================

pub fn parseEnumInitBraceFields(p: *Parser): ParseError!IdRange {
    let fields = ManagedVec<u32>.init(p.alloc);
    while (!p.check(TokenKind.RBrace) and !p.isAtEnd()) {
        if (p.check(TokenKind.Dot)) * = p.bump()?;
        const key = p.parseMemberIdent()?;
        if (p.check(TokenKind.Colon) or p.check(TokenKind.Assign)) {
            * = p.bump()?;
        } else {
            * = p.expect(TokenKind.Colon)?;
        }
        const val = parseExpr(p)?;
        const fid = p.pool.pushEnumInitField(EnumInitField{ key: key, val: val }) catch return ParseError.OutOfMemory;
        fields.push(fid) catch return ParseError.OutOfMemory;
        if (p.check(TokenKind.Comma)) * = p.bump()?;
    }
    return p.pool.pushIdList(fields.asSlice()) catch return ParseError.OutOfMemory;
}

pub fn parseEnumInitThisFields(p: *Parser): ParseError!IdRange {
    let fields = ManagedVec<u32>.init(p.alloc);
    while (!p.check(TokenKind.RBrace) and !p.isAtEnd()) {
        if (p.check(TokenKind.Dot)) * = p.bump()?;
        const key = p.parseMemberIdent()?;
        let val: ExprId = NO_NODE;
        if (p.check(TokenKind.Colon) or p.check(TokenKind.Assign)) {
            * = p.bump()?;
            val = parseExpr(p)?;
        } else if (p.check(TokenKind.Comma) or p.check(TokenKind.RBrace)) {
            val = p.pool.pushExpr(Expr{ Ident: key }) catch return ParseError.OutOfMemory;
        } else {
            * = p.expect(TokenKind.Colon)?;
            val = parseExpr(p)?;
        }
        const fid = p.pool.pushEnumInitField(EnumInitField{ key: key, val: val }) catch return ParseError.OutOfMemory;
        fields.push(fid) catch return ParseError.OutOfMemory;
        if (p.check(TokenKind.Comma)) * = p.bump()?;
    }
    return p.pool.pushIdList(fields.asSlice()) catch return ParseError.OutOfMemory;
}

pub fn parseDelimitedExprList(p: *Parser, close_tok: TokenKind): ParseError!IdRange {
    let args = ManagedVec<u32>.init(p.alloc);
    while (!p.check(close_tok) and !p.isAtEnd()) {
        const arg = parseExpr(p)?;
        args.push(arg) catch return ParseError.OutOfMemory;
        if (p.check(TokenKind.Comma)) * = p.bump()?;
    }
    return p.pool.pushIdList(args.asSlice()) catch return ParseError.OutOfMemory;
}

pub fn parseObjectFields(p: *Parser, is_dot_brace: bool): ParseError!IdRange {
    let field_ids = ManagedVec<u32>.init(p.alloc);
    let shorthand_indices = ManagedVec<usize>.init(p.alloc);
    let has_positional = false;
    while (!p.check(TokenKind.RBrace) and !p.isAtEnd()) {
        if (p.check(TokenKind.DotDotDot)) {
            * = p.bump()?;
            const val = parseExpr(p)?;
            const fid = p.pool.pushObjectField(ObjectField{ key: null, val: val, is_spread: true }) catch return ParseError.OutOfMemory;
            field_ids.push(fid) catch return ParseError.OutOfMemory;
        } else if (is_dot_brace) {
            let is_dot_keyed = false;
            if (p.check(TokenKind.Dot) and !p.checkAt(1, TokenKind.LBrace)) {
                const snap = p.save();
                p.suppress_errors = true;
                * = p.bump() catch {};
                const id_res = p.parseMemberIdent() catch null;
                if (id_res != null and (p.check(TokenKind.Colon) or p.check(TokenKind.Assign))) {
                    is_dot_keyed = true;
                }
                p.restore(snap);
            }
            let is_bare_keyed = false;
            if (!is_dot_keyed) {
                const snap = p.save();
                p.suppress_errors = true;
                const id_res = p.parseMemberIdent() catch null;
                if (id_res != null and p.check(TokenKind.Colon)) {
                    is_bare_keyed = true;
                }
                p.restore(snap);
            }
            if (is_dot_keyed or is_bare_keyed) {
                if (is_dot_keyed) * = p.bump()?;
                const key = p.parseMemberIdent()?;
                * = p.bump()?;
                const val = parseExpr(p)?;
                const fid = p.pool.pushObjectField(ObjectField{ key: key, val: val, is_spread: false }) catch return ParseError.OutOfMemory;
                field_ids.push(fid) catch return ParseError.OutOfMemory;
            } else {
                const val = parseExpr(p)?;
                const fid = p.pool.pushObjectField(ObjectField{ key: null, val: val, is_spread: false }) catch return ParseError.OutOfMemory;
                field_ids.push(fid) catch return ParseError.OutOfMemory;
            }
        } else {
            const snap = p.save();
            const is_str = p.check(TokenKind.StringLiteral);
            let parsed_key: Ident? = null;
            if (is_str) {
                const tok = p.bump()?;
                const sym = p.internToken(tok)?;
                parsed_key = Ident.new(tok.span, sym);
            } else {
                p.suppress_errors = true;
                parsed_key = p.parseMemberIdent() catch null;
                p.suppress_errors = snap.suppress_errors;
            }
            if (key := parsed_key) {
                if (p.check(TokenKind.Colon) or p.check(TokenKind.Assign)) {
                    * = p.bump()?;
                    const val = parseExpr(p)?;
                    const fid = p.pool.pushObjectField(ObjectField{ key: key, val: val, is_spread: false }) catch return ParseError.OutOfMemory;
                    field_ids.push(fid) catch return ParseError.OutOfMemory;
                } else if ((p.check(TokenKind.Comma) or p.check(TokenKind.RBrace)) and !is_str) {
                    const val = p.pool.pushExpr(Expr{ Ident: key }) catch return ParseError.OutOfMemory;
                    const fid = p.pool.pushObjectField(ObjectField{ key: key, val: val, is_spread: false }) catch return ParseError.OutOfMemory;
                    shorthand_indices.push(field_ids.len) catch return ParseError.OutOfMemory;
                    field_ids.push(fid) catch return ParseError.OutOfMemory;
                } else {
                    p.restore(snap);
                    const val = parseExpr(p)?;
                    has_positional = true;
                    const fid = p.pool.pushObjectField(ObjectField{ key: null, val: val, is_spread: false }) catch return ParseError.OutOfMemory;
                    field_ids.push(fid) catch return ParseError.OutOfMemory;
                }
            } else {
                p.restore(snap);
                const val = parseExpr(p)?;
                has_positional = true;
                const fid = p.pool.pushObjectField(ObjectField{ key: null, val: val, is_spread: false }) catch return ParseError.OutOfMemory;
                field_ids.push(fid) catch return ParseError.OutOfMemory;
            }
        }
        if (p.check(TokenKind.Comma)) * = p.bump()?;
    }
    * = p.expect(TokenKind.RBrace)?;
    if (has_positional) {
        let i: usize = 0;
        while (i < shorthand_indices.len) : (i += 1) {
            const idx = shorthand_indices.items[i];
            const fid = field_ids.items[idx] as usize;
            p.pool.object_fields.items[fid].key = null;
        }
    }
    return p.pool.pushIdList(field_ids.asSlice()) catch return ParseError.OutOfMemory;
}

pub fn parseArrowParams(p: *Parser): ParseError!IdRange {
    let params = ManagedVec<u32>.init(p.alloc);
    while (!p.check(TokenKind.RParen) and !p.isAtEnd()) {
        if (p.check(TokenKind.Star) or p.check(TokenKind.Mut) or p.check(TokenKind.Let)) {
            * = p.bump()?;
        }
        const id = p.parseIdent()?;
        const pid = p.pool.pushPattern(Pattern{ Ident: id }) catch return ParseError.OutOfMemory;
        params.push(pid) catch return ParseError.OutOfMemory;
        if (p.check(TokenKind.Colon)) {
            * = p.bump()?;
            * = parseType(p)?;
        }
        if (p.check(TokenKind.Comma)) * = p.bump()?;
    }
    * = p.expect(TokenKind.RParen)?;
    return p.pool.pushIdList(params.asSlice()) catch return ParseError.OutOfMemory;
}

// ============================================================================
// Raw Balanced Container & Pointer Zig Helpers
// ============================================================================

pub fn parseRawBalancedContainer(p: *Parser, start_idx: u32, start_end: u32): ParseError!ExprId {
    let brace_depth: i32 = 0;
    let paren_depth: i32 = 0;
    let bracket_depth: i32 = 0;
    let had_brace = false;
    let end_idx = start_end;
    while (!p.isAtEnd()) {
        const k = p.peekKind();
        if (k == TokenKind.LBrace) {
            brace_depth += 1;
            had_brace = true;
        } else if (k == TokenKind.RBrace) {
            if (brace_depth == 0) break;
            brace_depth -= 1;
            if (brace_depth == 0 and paren_depth == 0 and bracket_depth == 0 and had_brace) {
                const tok = p.bump()?;
                end_idx = tok.span.end;
                break;
            }
        } else if (k == TokenKind.LParen) {
            paren_depth += 1;
        } else if (k == TokenKind.RParen) {
            if (paren_depth > 0) paren_depth -= 1;
        } else if (k == TokenKind.LBracket) {
            bracket_depth += 1;
        } else if (k == TokenKind.RBracket) {
            if (bracket_depth > 0) bracket_depth -= 1;
        }
        const tok = p.bump()?;
        end_idx = tok.span.end;
    }
    const code = if (end_idx > start_idx) StrRef.fromSource(start_idx, end_idx - start_idx) else StrRef.empty();
    return p.pool.pushExpr(Expr{
        Zig: ZigEscapeExpr{ span: Span.new(start_idx, end_idx), code: code },
    }) catch return ParseError.OutOfMemory;
}

pub fn parseRawQuestionZig(p: *Parser, start_idx: u32, start_end: u32): ParseError!ExprId {
    let brace_depth: i32 = 0;
    let paren_depth: i32 = 0;
    let bracket_depth: i32 = 0;
    let end_idx = start_end;
    while (!p.isAtEnd()) {
        const k = p.peekKind();
        if (k == TokenKind.Semicolon or k == TokenKind.Comma) {
            if (brace_depth == 0 and paren_depth == 0 and bracket_depth == 0) break;
        } else if (k == TokenKind.LBrace) {
            brace_depth += 1;
        } else if (k == TokenKind.RBrace) {
            if (brace_depth == 0 and paren_depth == 0 and bracket_depth == 0) break;
            brace_depth -= 1;
        } else if (k == TokenKind.LParen) {
            paren_depth += 1;
        } else if (k == TokenKind.RParen) {
            if (paren_depth > 0) paren_depth -= 1;
        } else if (k == TokenKind.LBracket) {
            bracket_depth += 1;
        } else if (k == TokenKind.RBracket) {
            if (bracket_depth > 0) bracket_depth -= 1;
        }
        const tok = p.bump()?;
        end_idx = tok.span.end;
    }
    const code = if (end_idx > start_idx) StrRef.fromSource(start_idx, end_idx - start_idx) else StrRef.empty();
    return p.pool.pushExpr(Expr{
        Zig: ZigEscapeExpr{ span: Span.new(start_idx, end_idx), code: code },
    }) catch return ParseError.OutOfMemory;
}

pub fn parseRawStarTypeZig(p: *Parser, start_idx: u32, start_end: u32): ParseError!ExprId {
    let brace_depth: i32 = 0;
    let paren_depth: i32 = 0;
    let bracket_depth: i32 = 0;
    let end_idx = start_end;
    while (!p.isAtEnd()) {
        const k = p.peekKind();
        const at_zero = brace_depth == 0 and paren_depth == 0 and bracket_depth == 0;
        const stop_tok = match (k) {
            TokenKind.Semicolon, TokenKind.Comma, TokenKind.Eq, TokenKind.NotEq,
            TokenKind.Less, TokenKind.LessEq, TokenKind.Greater, TokenKind.GreaterEq,
            TokenKind.AmpAmp, TokenKind.PipePipe, TokenKind.Question, TokenKind.Colon,
            TokenKind.FatArrow, TokenKind.Assign => true,
            else => false,
        };
        if (stop_tok and at_zero) break;
        if (k == TokenKind.LBrace) {
            brace_depth += 1;
        } else if (k == TokenKind.RBrace) {
            if (at_zero) break;
            brace_depth -= 1;
        } else if (k == TokenKind.LParen) {
            paren_depth += 1;
        } else if (k == TokenKind.RParen) {
            if (at_zero) break;
            if (paren_depth > 0) paren_depth -= 1;
        } else if (k == TokenKind.LBracket) {
            bracket_depth += 1;
        } else if (k == TokenKind.RBracket) {
            if (at_zero) break;
            if (bracket_depth > 0) bracket_depth -= 1;
        } else if (k == TokenKind.Ident and at_zero) {
            const txt = p.tokenText(p.peek());
            if (std.mem.eql(u8, txt, "else") or std.mem.eql(u8, txt, "and") or std.mem.eql(u8, txt, "or")) {
                break;
            }
        }
        const tok = p.bump()?;
        end_idx = tok.span.end;
    }
    const code = if (end_idx > start_idx) StrRef.fromSource(start_idx, end_idx - start_idx) else StrRef.empty();
    return p.pool.pushExpr(Expr{
        Zig: ZigEscapeExpr{ span: Span.new(start_idx, end_idx), code: code },
    }) catch return ParseError.OutOfMemory;
}

// ============================================================================
// Template String Literal (`a ${expr} b`) & Regex Literal (/pat/flags)
// ============================================================================

pub fn parseTemplateLiteral(p: *Parser, tok: Token): ParseError!ExprId {
    const raw = p.tokenText(tok);
    let quasis = ManagedVec<u32>.init(p.alloc);
    let exprs = ManagedVec<u32>.init(p.alloc);
    let cur_quasi = OwnedBytes.init(p.alloc);
    let i: usize = 0;
    while (i < raw.len) {
        if (raw[i] == '\\' and i + 1 < raw.len) {
            const nc = raw[i + 1];
            if (nc == '$' or nc == '`' or nc == '\\') {
                cur_quasi.appendByte(nc) catch return ParseError.OutOfMemory;
                i += 2;
                continue;
            }
        }
        if (raw[i] == '$' and i + 1 < raw.len and raw[i + 1] == '{') {
            const qref = p.internSlice(cur_quasi.asSlice())?;
            const qid = p.pool.pushStr(qref) catch return ParseError.OutOfMemory;
            quasis.push(qid) catch return ParseError.OutOfMemory;
            cur_quasi.clear();
            i += 2;
            let brace_depth: i32 = 1;
            let expr_buf = OwnedBytes.init(p.alloc);
            let in_sq = false;
            let in_dq = false;
            let esc = false;
            while (i < raw.len) {
                const c = raw[i];
                if (esc) {
                    esc = false;
                } else if (c == '\\') {
                    esc = true;
                } else if (c == '"' and !in_sq) {
                    in_dq = !in_dq;
                } else if (c == '\'' and !in_dq) {
                    in_sq = !in_sq;
                } else if (!in_sq and !in_dq) {
                    if (c == '{') {
                        brace_depth += 1;
                    } else if (c == '}') {
                        brace_depth -= 1;
                        if (brace_depth == 0) break;
                    }
                }
                expr_buf.appendByte(c) catch return ParseError.OutOfMemory;
                i += 1;
            }
            if (brace_depth != 0) {
                p.emitUnexpected(TokenKind.Error, tok.span)?;
                return ParseError.SyntaxError;
            }
            i += 1;
            const sub_src = expr_buf.asSlice();
            let lex_out = tokenize(p.alloc, sub_src) catch return ParseError.OutOfMemory;
            poolifySubTokens(sub_src, &lex_out)?;
            let sub_p = Parser.init(
                p.alloc,
                sub_src,
                lex_out.tokens.asSlice(),
                lex_out.string_pool.asSlice(),
                p.pool,
                p.diags,
                p.limits,
            );
            const sub_expr = parseExpr(&sub_p)?;
            exprs.push(sub_expr) catch return ParseError.OutOfMemory;
        } else {
            cur_quasi.appendByte(raw[i]) catch return ParseError.OutOfMemory;
            i += 1;
        }
    }
    const last_qref = p.internSlice(cur_quasi.asSlice())?;
    const last_qid = p.pool.pushStr(last_qref) catch return ParseError.OutOfMemory;
    quasis.push(last_qid) catch return ParseError.OutOfMemory;
    const qrange = p.pool.pushIdList(quasis.asSlice()) catch return ParseError.OutOfMemory;
    const erange = p.pool.pushIdList(exprs.asSlice()) catch return ParseError.OutOfMemory;
    const tid = p.pool.pushTemplate(TemplateLit{
        span: tok.span,
        quasis: qrange,
        expressions: erange,
    }) catch return ParseError.OutOfMemory;
    return p.pool.pushExpr(Expr{ Template: tid }) catch return ParseError.OutOfMemory;
}

pub fn parseRegexLiteral(p: *Parser, slash_span: Span): ParseError!ExprId {
    const bytes = p.source;
    let pos = slash_span.end as usize;
    let in_class = false;
    let escaped = false;
    let closed = false;
    while (pos < bytes.len) {
        const b = bytes[pos];
        if (escaped) {
            escaped = false;
            pos += 1;
            continue;
        }
        if (b == '\\') {
            escaped = true;
            pos += 1;
            continue;
        }
        if (b == '\n' or b == '\r') break;
        if (b == '[') {
            in_class = true;
            pos += 1;
            continue;
        }
        if (b == ']' and in_class) {
            in_class = false;
            pos += 1;
            continue;
        }
        if (b == '/' and !in_class) {
            closed = true;
            break;
        }
        pos += 1;
    }
    if (!closed) {
        p.emitUnexpected(TokenKind.Slash, slash_span)?;
        return ParseError.SyntaxError;
    }
    const raw_pat = bytes[(slash_span.end as usize)..pos];
    let pat_buf = OwnedBytes.init(p.alloc);
    let idx: usize = 0;
    while (idx < raw_pat.len) {
        const c = raw_pat[idx];
        if (c == '\\') {
            idx += 1;
            if (idx < raw_pat.len) {
                const nc = raw_pat[idx];
                if (nc == '/') {
                    pat_buf.appendByte('/') catch return ParseError.OutOfMemory;
                } else if (nc == 'n' or nc == 'r' or nc == 't' or nc == '0' or nc == '"') {
                    pat_buf.appendByte('\\') catch return ParseError.OutOfMemory;
                    pat_buf.appendByte(nc) catch return ParseError.OutOfMemory;
                } else {
                    pat_buf.appendSlice("\\\\") catch return ParseError.OutOfMemory;
                    pat_buf.appendByte(nc) catch return ParseError.OutOfMemory;
                }
                idx += 1;
            }
        } else {
            pat_buf.appendByte(c) catch return ParseError.OutOfMemory;
            idx += 1;
        }
    }
    pos += 1;
    const flag_start = pos;
    while (pos < bytes.len and ((bytes[pos] >= 'a' and bytes[pos] <= 'z') or (bytes[pos] >= 'A' and bytes[pos] <= 'Z'))) {
        pos += 1;
    }
    const flags_ref = if (pos > flag_start) StrRef.fromSource(flag_start as u32, (pos - flag_start) as u32) else StrRef.empty();
    const pat_ref = p.internSlice(pat_buf.asSlice())?;
    const end_u32 = pos as u32;
    while (!p.isAtEnd() and p.tokens[p.pos].span.start < end_u32) {
        p.pos += 1;
    }
    p.prev_token_end = end_u32;
    const full_span = Span.new(slash_span.start, end_u32);
    const reg_sym = p.internSlice("RegExp")?;
    const callee = p.pool.pushExpr(Expr{ Ident: Ident.new(full_span, reg_sym) }) catch return ParseError.OutOfMemory;
    const a1 = p.pool.pushExpr(Expr{ Lit: Lit{ Str: pat_ref } }) catch return ParseError.OutOfMemory;
    const a2 = p.pool.pushExpr(Expr{ Lit: Lit{ Str: flags_ref } }) catch return ParseError.OutOfMemory;
    const pair: [u32; 2] = [a1, a2];
    const args = p.pool.pushIdList(&pair) catch return ParseError.OutOfMemory;
    return p.pool.pushExpr(Expr{
        New: CallExpr{ span: full_span, callee: callee, args: args, is_comptime: false },
    }) catch return ParseError.OutOfMemory;
}

// ============================================================================
// Bracket Primary (`[a, b]`, `[val; n]`, `[]T`, `[:0]T`, `[*c]T`, `[N]T`)
// ============================================================================

fn isBracketTypeFollow(k: TokenKind): bool {
    return match (k) {
        TokenKind.U8, TokenKind.I8, TokenKind.U16, TokenKind.I16,
        TokenKind.U32, TokenKind.I32, TokenKind.U64, TokenKind.I64,
        TokenKind.U128, TokenKind.I128, TokenKind.USize, TokenKind.ISize,
        TokenKind.F32, TokenKind.F64, TokenKind.Bool, TokenKind.String,
        TokenKind.Void, TokenKind.Any, TokenKind.CStr, TokenKind.LBracket,
        TokenKind.Star, TokenKind.Ident => true,
        else => false,
    };
}

pub fn parseBracketPrimary(p: *Parser, lbracket_span: Span): ParseError!ExprId {
    if (p.check(TokenKind.RBracket)) {
        * = p.bump()?;
        let qual_buf = OwnedBytes.init(p.alloc);
        const has_const = parsePtrQualifiers(p, &qual_buf)?;
        if (qual_buf.len > 0 or has_const or isBracketTypeFollow(p.peekKind())) {
            const elem_ty = parseTypePrimary(p)?;
            let ty: TypeId = NO_NODE;
            if (qual_buf.len > 0) {
                const qualified = applyPtrQualifiers(p, elem_ty, qual_buf.asSlice(), has_const)?;
                ty = p.pool.pushType(TypeNode{ Array: qualified }) catch return ParseError.OutOfMemory;
            } else if (has_const) {
                const arr_ty = p.pool.pushType(TypeNode{ Array: elem_ty }) catch return ParseError.OutOfMemory;
                ty = p.pool.pushType(TypeNode{
                    BorrowType: BorrowTypeNode{ inner: arr_ty, is_mut: false, lifetimes: IdRange.empty() },
                }) catch return ParseError.OutOfMemory;
            } else {
                ty = p.pool.pushType(TypeNode{ Array: elem_ty }) catch return ParseError.OutOfMemory;
            }
            ty = parsePostfixTypeModifiers(p, ty)?;
            const end_pos = p.peekSpan().start;
            return p.pool.pushExpr(Expr{
                TypeVal: TypeSpanExpr{ span: Span.new(lbracket_span.start, end_pos), target_ty: ty },
            }) catch return ParseError.OutOfMemory;
        }
        return p.pool.pushExpr(Expr{ Array: IdRange.empty() }) catch return ParseError.OutOfMemory;
    }
    if (p.check(TokenKind.Colon) or p.check(TokenKind.Star)) {
        const is_sentinel_slice = p.check(TokenKind.Colon);
        * = p.bump()?;
        let is_c_ptr = false;
        let sentinel_buf = OwnedBytes.init(p.alloc);
        if (is_sentinel_slice) {
            const tok = p.bump()?;
            if (tok.kind == TokenKind.IntLiteral) {
                let nb: [48]u8 = undefined;
                const s = std.fmt.bufPrint(&nb, "{d}", .{tok.int_val}) catch "0";
                sentinel_buf.appendSlice(s) catch return ParseError.OutOfMemory;
            } else if (tok.kind == TokenKind.Ident) {
                sentinel_buf.appendSlice(p.tokenText(tok)) catch return ParseError.OutOfMemory;
            } else if (tok.kind == TokenKind.Null) {
                sentinel_buf.appendSlice("null") catch return ParseError.OutOfMemory;
            } else {
                sentinel_buf.appendByte('0') catch return ParseError.OutOfMemory;
            }
        } else {
            if (p.check(TokenKind.Ident) and std.mem.eql(u8, p.tokenText(p.peek()), "c")) {
                * = p.bump()?;
                is_c_ptr = true;
            } else if (p.check(TokenKind.Colon)) {
                * = p.bump()?;
                const tok = p.bump()?;
                if (tok.kind == TokenKind.IntLiteral) {
                    let nb: [48]u8 = undefined;
                    const s = std.fmt.bufPrint(&nb, "{d}", .{tok.int_val}) catch "0";
                    sentinel_buf.appendSlice(s) catch return ParseError.OutOfMemory;
                } else if (tok.kind == TokenKind.Ident) {
                    sentinel_buf.appendSlice(p.tokenText(tok)) catch return ParseError.OutOfMemory;
                } else if (tok.kind == TokenKind.Null) {
                    sentinel_buf.appendSlice("null") catch return ParseError.OutOfMemory;
                } else {
                    sentinel_buf.appendByte('0') catch return ParseError.OutOfMemory;
                }
            }
        }
        * = p.expect(TokenKind.RBracket)?;
        let has_const = false;
        if (p.check(TokenKind.Const)) {
            * = p.bump()?;
            has_const = true;
        }
        const elem_ty = parseTypePrimary(p)?;
        let sym_buf = OwnedBytes.init(p.alloc);
        if (is_sentinel_slice) {
            sym_buf.appendSlice("[:") catch return ParseError.OutOfMemory;
            sym_buf.appendSlice(sentinel_buf.asSlice()) catch return ParseError.OutOfMemory;
            sym_buf.appendByte(']') catch return ParseError.OutOfMemory;
        } else if (is_c_ptr) {
            sym_buf.appendSlice("[*c]") catch return ParseError.OutOfMemory;
        } else if (sentinel_buf.len > 0) {
            sym_buf.appendSlice("[*:") catch return ParseError.OutOfMemory;
            sym_buf.appendSlice(sentinel_buf.asSlice()) catch return ParseError.OutOfMemory;
            sym_buf.appendByte(']') catch return ParseError.OutOfMemory;
        } else {
            sym_buf.appendSlice("[*]") catch return ParseError.OutOfMemory;
        }
        if (has_const) {
            sym_buf.appendSlice("const ") catch return ParseError.OutOfMemory;
        }
        typeToStr(p, elem_ty, &sym_buf)?;
        const sym = p.internSlice(sym_buf.asSlice())?;
        const ref_ty = p.pool.pushType(TypeNode{ Ref: Ident.new(lbracket_span, sym) }) catch return ParseError.OutOfMemory;
        const end_pos = p.peekSpan().start;
        return p.pool.pushExpr(Expr{
            TypeVal: TypeSpanExpr{ span: Span.new(lbracket_span.start, end_pos), target_ty: ref_ty },
        }) catch return ParseError.OutOfMemory;
    }
    const size_start = p.peekSpan().start;
    const first = parseExpr(p)?;
    if (p.check(TokenKind.Semicolon)) {
        * = p.bump()?;
        const count = parseExpr(p)?;
        * = p.expect(TokenKind.RBracket)?;
        return p.pool.pushExpr(Expr{
            ArrayRepeat: ArrayRepeatExpr{ val: first, count: count },
        }) catch return ParseError.OutOfMemory;
    }
    let elements = ManagedVec<u32>.init(p.alloc);
    elements.push(first) catch return ParseError.OutOfMemory;
    let had_comma = false;
    if (p.check(TokenKind.Comma)) {
        had_comma = true;
        * = p.bump()?;
        while (!p.check(TokenKind.RBracket) and !p.isAtEnd()) {
            const elem = parseExpr(p)?;
            elements.push(elem) catch return ParseError.OutOfMemory;
            if (p.check(TokenKind.Comma)) * = p.bump()?;
        }
    }
    const rbracket_span = p.expect(TokenKind.RBracket)?;
    if (elements.len == 1 and !had_comma) {
        const nk = p.peekKind();
        const is_adj_type = isBracketTypeFollow(nk) or nk == TokenKind.Const or (nk == TokenKind.Star and (
            p.checkAt(1, TokenKind.Const) or p.checkAt(1, TokenKind.Bang) or isBracketTypeFollow(p.peekKindAt(1))
        ));
        if (is_adj_type) {
            const first_node = p.pool.getExpr(first);
            let arr_size = ArraySize{ Expr: StrRef.empty() };
            switch (first_node) {
                .Lit lit => {
                    switch (lit) {
                        .Int n => { arr_size = ArraySize{ Literal: n as usize }; },
                        else => {
                            const raw_sz = trimSlice(sourceSlice(p, size_start, rbracket_span.start));
                            const sref = p.internSlice(raw_sz)?;
                            arr_size = ArraySize{ Expr: sref };
                        },
                    }
                },
                .Ident id => { arr_size = ArraySize{ Ident: id }; },
                else => {
                    const raw_sz = trimSlice(sourceSlice(p, size_start, rbracket_span.start));
                    const sref = p.internSlice(raw_sz)?;
                    arr_size = ArraySize{ Expr: sref };
                },
            }
            const elem_ty = parseType(p)?;
            const end_pos = p.peekSpan().start;
            const fa_ty = p.pool.pushType(TypeNode{
                FixedArray: FixedArrayType{ elem: elem_ty, size: arr_size },
            }) catch return ParseError.OutOfMemory;
            return p.pool.pushExpr(Expr{
                TypeVal: TypeSpanExpr{ span: Span.new(lbracket_span.start, end_pos), target_ty: fa_ty },
            }) catch return ParseError.OutOfMemory;
        }
    }
    const range = p.pool.pushIdList(elements.asSlice()) catch return ParseError.OutOfMemory;
    return p.pool.pushExpr(Expr{ Array: range }) catch return ParseError.OutOfMemory;
}

// ============================================================================
// Match Expression & While Expression Helpers
// ============================================================================

pub fn parseMatchExpr(p: *Parser): ParseError!MatchExprId {
    const start = p.peekSpan().start;
    const disc = parseExpr(p)?;
    * = p.expect(TokenKind.LBrace)?;
    let arms = ManagedVec<u32>.init(p.alloc);
    while (!p.check(TokenKind.RBrace) and !p.isAtEnd()) {
        let is_inline = false;
        if (p.check(TokenKind.Ident) and std.mem.eql(u8, p.tokenText(p.peek()), "inline")) {
            * = p.bump()?;
            is_inline = true;
        }
        p.in_switch_arm += 1;
        const pat = parsePattern(p) catch (e) {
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
            const g_res = parseExpr(p) catch (e) {
                p.in_match_guard = prev_guard;
                return e;
            };
            p.in_match_guard = prev_guard;
            guard = g_res;
        }
        * = p.expect(TokenKind.FatArrow)?;
        let capture: Ident? = pre_capture;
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
            body = p.pool.pushStmt(Stmt{ Block: blk }) catch return ParseError.OutOfMemory;
        } else if (p.check(TokenKind.Return)) {
            const ret_span = p.expect(TokenKind.Return)?;
            let arg: ExprId = NO_NODE;
            const nk = p.peekKind();
            const is_term = nk == TokenKind.Semicolon or nk == TokenKind.RBrace or nk == TokenKind.RParen or nk == TokenKind.Comma or nk == TokenKind.Eof;
            if (!is_term and !hasNewlineBetween(p, ret_span.end, p.peekSpan().start)) {
                arg = parseExpr(p)?;
            }
            const ret_end = if (p.prev_token_end > ret_span.end) p.prev_token_end else ret_span.end;
            body = p.pool.pushStmt(Stmt{
                Return: ReturnStmt{ span: Span.new(ret_span.start, ret_end), arg: arg },
            }) catch return ParseError.OutOfMemory;
        } else {
            const expr = parseExpr(p)?;
            body = p.pool.pushStmt(Stmt{ Expr: expr }) catch return ParseError.OutOfMemory;
        }
        if (p.check(TokenKind.Comma) or p.check(TokenKind.Semicolon)) {
            * = p.bump()?;
        }
        const arm_id = p.pool.pushMatchArm(MatchArm{
            span: Span.empty(),
            pat: pat,
            guard: guard,
            body: body,
            is_inline: is_inline,
            capture: capture,
            is_capture_ptr: is_capture_ptr,
        }) catch return ParseError.OutOfMemory;
        arms.push(arm_id) catch return ParseError.OutOfMemory;
    }
    const end = (p.expect(TokenKind.RBrace)?).end;
    const arm_range = p.pool.pushIdList(arms.asSlice()) catch return ParseError.OutOfMemory;
    return p.pool.pushMatchExpr(MatchExpr{
        span: Span.new(start, end),
        disc: disc,
        arms: arm_range,
    }) catch return ParseError.OutOfMemory;
}

pub fn parseWhileAfterKw(p: *Parser, start: u32): ParseError!WhileStmtId {
    if (!p.check(TokenKind.LParen)) {
        p.pushDiag(
            "E0101",
            "CP Syntax Error: 'while' condition requires parentheses.",
            p.peekSpan(),
            "in CP, while loops require parentheses around the condition.",
            "in CP, while loops require parentheses around the condition.",
            "wrap the condition in parentheses: while (condition) { ... }",
        )?;
        return ParseError.SyntaxError;
    }
    * = p.expect(TokenKind.LParen)?;
    let capture: Ident? = null;
    let is_ptr_capture = false;
    if (p.check(TokenKind.Let) or p.check(TokenKind.Const)) {
        const kw = p.bump()?;
        if (p.check(TokenKind.Star) or p.check(TokenKind.Mut)) {
            * = p.bump()?;
            is_ptr_capture = true;
        }
        const cap_id = p.parseIdent()?;
        const assign_span = if (p.check(TokenKind.ColonAssign)) (p.bump()?).span else p.expect(TokenKind.Assign)?;
        p.pushDiag(
            "E0126",
            "'let'/'const' is not used in 'while' optional/iterator unwrapping; use ':='",
            Span.new(kw.span.start, assign_span.end),
            "in CP, conditional optional/iterator unwrapping uses Walrus ':=' syntax without 'let' or 'const'.",
            "use 'while (v := expr)' for value capture or 'while (*v := expr)' for pointer/mutable capture.",
            "use 'while (v := expr)'",
        )?;
        capture = cap_id;
    } else if ((p.check(TokenKind.Star) or p.check(TokenKind.Mut)) and isContextualIdent(p.peekKindAt(1))) {
        const snap = p.save();
        p.suppress_errors = true;
        * = p.bump() catch {};
        const cid = p.parseIdent() catch null;
        const is_walrus = cid != null and p.check(TokenKind.ColonAssign);
        p.restore(snap);
        if (is_walrus) {
            * = p.bump()?;
            is_ptr_capture = true;
            capture = p.parseIdent()?;
            * = p.expect(TokenKind.ColonAssign)?;
        }
    } else if (isContextualIdent(p.peekKind()) and p.checkAt(1, TokenKind.ColonAssign)) {
        capture = p.parseIdent()?;
        * = p.expect(TokenKind.ColonAssign)?;
    }
    const cond = parseExpr(p)?;
    * = p.expect(TokenKind.RParen)?;
    if (capture == null and p.check(TokenKind.Pipe)) {
        const p_start = (p.bump()?).span;
        if (p.check(TokenKind.Star) or p.check(TokenKind.Mut)) {
            * = p.bump()?;
            is_ptr_capture = true;
        }
        const cap_id = p.parseIdent()?;
        const p_end = p.expect(TokenKind.Pipe)?;
        p.pushDiag(
            "E0118",
            "Zig-style '|capture|' syntax is abolished in 'while' statement",
            Span.new(p_start.start, p_end.end),
            "trailing '|v|' capture after parentheses is Zig syntax and is abolished in CP.",
            "in CP, optional/iterator unwrapping uses ':=' inside parentheses.",
            "use 'while (v := expr) { ... }'",
        )?;
        capture = cap_id;
    }
    let continue_expr: ExprId = NO_NODE;
    if (p.check(TokenKind.Colon) and p.checkAt(1, TokenKind.LParen)) {
        * = p.bump()?;
        * = p.bump()?;
        continue_expr = parseExpr(p)?;
        * = p.expect(TokenKind.RParen)?;
    }
    const blk = parseBlock(p)?;
    const end = blk.span.end;
    const body_stmt = p.pool.pushStmt(Stmt{ Block: blk }) catch return ParseError.OutOfMemory;
    return p.pool.pushWhileStmt(WhileStmt{
        span: Span.new(start, end),
        cond: cond,
        body: body_stmt,
        capture: capture,
        is_ptr_capture: is_ptr_capture,
        label: null,
        continue_expr: continue_expr,
        is_inline: false,
    }) catch return ParseError.OutOfMemory;
}

// ============================================================================
// `@` Expressions & Identifier Primary Expressions
// ============================================================================

pub fn parseAtExpr(p: *Parser, at_span: Span): ParseError!ExprId {
    if (p.check(TokenKind.LBrace)) {
        const blk = parseBlock(p)?;
        return p.pool.pushExpr(Expr{ Comptime: blk }) catch return ParseError.OutOfMemory;
    }
    if (p.check(TokenKind.If)) {
        * = p.bump()?;
        * = p.expect(TokenKind.LParen)?;
        const cond = parseExpr(p)?;
        * = p.expect(TokenKind.RParen)?;
        if (p.check(TokenKind.FatArrow)) * = p.bump()?;
        const cons = parseExpr(p)?;
        * = p.expect(TokenKind.Else)?;
        const alt = parseExpr(p)?;
        const end = exprRightSpan(p, alt).end;
        const iid = p.pool.pushIfExpr(IfExpr{
            span: Span.new(at_span.start, end),
            cond: cond,
            cons: cons,
            alt: alt,
            is_comptime: true,
            capture: null,
            is_ptr_capture: false,
        }) catch return ParseError.OutOfMemory;
        return p.pool.pushExpr(Expr{ If: iid }) catch return ParseError.OutOfMemory;
    }
    const ident = p.parseMemberIdent()?;
    let name_buf = OwnedBytes.init(p.alloc);
    name_buf.appendByte('@') catch return ParseError.OutOfMemory;
    name_buf.appendSlice(p.pool.identText(p.source, ident)) catch return ParseError.OutOfMemory;
    const name_sl = name_buf.asSlice();
    if (std.mem.eql(u8, name_sl, "@is_beam") or std.mem.eql(u8, name_sl, "@is_nest") or std.mem.eql(u8, name_sl, "@build_profile")) {
        const sym = p.internSlice(name_sl)?;
        return p.pool.pushExpr(Expr{ Ident: Ident.new(Span.new(at_span.start, ident.span.end), sym) }) catch return ParseError.OutOfMemory;
    }
    if (std.mem.eql(u8, name_sl, "@c")) {
        if (p.check(TokenKind.Fn)) {
            const ty = parseFnTypeSig(p, true)?;
            const end = p.peekSpan().start;
            return p.pool.pushExpr(Expr{ TypeVal: TypeSpanExpr{ span: Span.new(at_span.start, end), target_ty: ty } }) catch return ParseError.OutOfMemory;
        }
        if (p.check(TokenKind.LParen)) {
            if (p.checkAt(1, TokenKind.LParen)) {
                * = p.bump()?;
                const ty = parseFnTypeSigBody(p, true)?;
                const end = (p.expect(TokenKind.RParen)?).end;
                return p.pool.pushExpr(Expr{ TypeVal: TypeSpanExpr{ span: Span.new(at_span.start, end), target_ty: ty } }) catch return ParseError.OutOfMemory;
            }
            const snap = p.save();
            p.suppress_errors = true;
            * = p.bump() catch {};
            let depth: i32 = 1;
            while (depth > 0 and !p.isAtEnd()) {
                const tok = p.bump() catch break;
                if (tok.kind == TokenKind.LParen) depth += 1;
                else if (tok.kind == TokenKind.RParen) depth -= 1;
            }
            const is_fn_sig = p.check(TokenKind.Colon) or p.check(TokenKind.Arrow);
            p.restore(snap);
            if (is_fn_sig) {
                const ty = parseFnTypeSigBody(p, true)?;
                const end = p.peekSpan().start;
                return p.pool.pushExpr(Expr{ TypeVal: TypeSpanExpr{ span: Span.new(at_span.start, end), target_ty: ty } }) catch return ParseError.OutOfMemory;
            }
        }
    }
    if (std.mem.eql(u8, name_sl, "@as")) {
        * = p.expect(TokenKind.LParen)?;
        const target_ty = parseType(p)?;
        * = p.expect(TokenKind.Comma)?;
        const expr = parseExpr(p)?;
        if (p.check(TokenKind.Comma)) * = p.bump()?;
        const end = (p.expect(TokenKind.RParen)?).end;
        return p.pool.pushExpr(Expr{
            Cast: CastExpr{ span: Span.new(at_span.start, end), expr: expr, target_ty: target_ty },
        }) catch return ParseError.OutOfMemory;
    }
    if (std.mem.eql(u8, name_sl, "@asm")) {
        if (p.check(TokenKind.Ident) and std.mem.eql(u8, p.tokenText(p.peek()), "volatile")) {
            * = p.bump()?;
        }
        * = p.expect(TokenKind.LParen)?;
        const inner_start = p.peekSpan().start;
        let p_depth: i32 = 1;
        let inner_end = inner_start;
        while (p_depth > 0 and !p.isAtEnd()) {
            const tok = p.bump()?;
            if (tok.kind == TokenKind.LParen) {
                p_depth += 1;
            } else if (tok.kind == TokenKind.RParen) {
                p_depth -= 1;
                if (p_depth == 0) {
                    inner_end = tok.span.start;
                    break;
                }
            }
        }
        const content = p.internSlice(trimSlice(sourceSlice(p, inner_start, inner_end)))?;
        const asm_end = p.peekSpan().start;
        return p.pool.pushExpr(Expr{
            InlineAsm: InlineAsmExpr{ span: Span.new(at_span.start, asm_end), is_volatile: true, content: content },
        }) catch return ParseError.OutOfMemory;
    }
    if (std.mem.eql(u8, name_sl, "@extern")) {
        * = p.expect(TokenKind.LParen)?;
        const ty_start = p.peekSpan().start;
        const target_ty = parseType(p)?;
        const ty_end = p.peekSpan().start;
        let args = ManagedVec<u32>.init(p.alloc);
        const tv = p.pool.pushExpr(Expr{
            TypeVal: TypeSpanExpr{ span: Span.new(ty_start, ty_end), target_ty: target_ty },
        }) catch return ParseError.OutOfMemory;
        args.push(tv) catch return ParseError.OutOfMemory;
        while (p.check(TokenKind.Comma)) {
            * = p.bump()?;
            if (p.check(TokenKind.RParen)) break;
            const a = parseExprMinPrec(p, 0)?;
            args.push(a) catch return ParseError.OutOfMemory;
        }
        const end = (p.expect(TokenKind.RParen)?).end;
        const name_ref = p.internSlice(name_sl)?;
        const arange = p.pool.pushIdList(args.asSlice()) catch return ParseError.OutOfMemory;
        return p.pool.pushExpr(Expr{
            Builtin: BuiltinCall{ span: Span.new(at_span.start, end), name: name_ref, args: arange },
        }) catch return ParseError.OutOfMemory;
    }
    if (std.mem.eql(u8, name_sl, "@map") or std.mem.eql(u8, name_sl, "@comptimeMap") or std.mem.eql(u8, name_sl, "@comptime_map")) {
        * = p.expect(TokenKind.LParen)?;
        let target_ty: TypeId = NO_NODE;
        let entries = IdRange.empty();
        if (p.check(TokenKind.LBrace)) {
            * = p.bump()?;
            entries = parseObjectFields(p, false)?;
        } else {
            let ty = parseType(p)?;
            * = p.expect(TokenKind.Comma)?;
            if (!p.check(TokenKind.LBrace)) {
                ty = parseType(p)?;
                * = p.expect(TokenKind.Comma)?;
            }
            * = p.expect(TokenKind.LBrace)?;
            entries = parseObjectFields(p, false)?;
            target_ty = ty;
        }
        const end = (p.expect(TokenKind.RParen)?).end;
        return p.pool.pushExpr(Expr{
            ComptimeMap: ComptimeMapExpr{
                span: Span.new(at_span.start, end),
                target_ty: target_ty,
                entries: entries,
            },
        }) catch return ParseError.OutOfMemory;
    }
    * = p.expect(TokenKind.LParen)?;
    let args = ManagedVec<u32>.init(p.alloc);
    while (!p.check(TokenKind.RParen) and !p.isAtEnd()) {
        const a = parseExprMinPrec(p, 0)?;
        args.push(a) catch return ParseError.OutOfMemory;
        if (p.check(TokenKind.Comma)) * = p.bump()?;
    }
    const end = (p.expect(TokenKind.RParen)?).end;
    if (std.mem.eql(u8, name_sl, "@This") and args.len == 0 and p.check(TokenKind.LBrace)) {
        * = p.bump()?;
        const fields = parseEnumInitThisFields(p)?;
        const init_end = (p.expect(TokenKind.RBrace)?).end;
        const this_sym = p.internSlice("@This()")?;
        const eid = p.pool.pushEnumInit(EnumInitExpr{
            span: Span.new(at_span.start, init_end),
            enum_name: Ident.new(Span.new(at_span.start, end), this_sym),
            variant_name: Ident.new(Span.new(end, end), StrRef.empty()),
            fields: fields,
            tuple_args: null,
        }) catch return ParseError.OutOfMemory;
        return p.pool.pushExpr(Expr{ EnumInit: eid }) catch return ParseError.OutOfMemory;
    }
    const name_ref = p.internSlice(name_sl)?;
    const arange = p.pool.pushIdList(args.asSlice()) catch return ParseError.OutOfMemory;
    return p.pool.pushExpr(Expr{
        Builtin: BuiltinCall{ span: Span.new(at_span.start, end), name: name_ref, args: arange },
    }) catch return ParseError.OutOfMemory;
}

pub fn parseIdentPrimary(p: *Parser, tok: Token): ParseError!ExprId {
    const span = tok.span;
    const raw_sym = p.tokenText(tok);
    if (std.mem.eql(u8, raw_sym, "asm")) {
        if (p.check(TokenKind.Ident) and std.mem.eql(u8, p.tokenText(p.peek()), "volatile")) {
            * = p.bump()?;
        }
        if (p.check(TokenKind.LParen)) {
            * = p.bump()?;
            const inner_start = p.peekSpan().start;
            let p_depth: i32 = 1;
            let inner_end = inner_start;
            while (p_depth > 0 and !p.isAtEnd()) {
                const t = p.bump()?;
                if (t.kind == TokenKind.LParen) {
                    p_depth += 1;
                } else if (t.kind == TokenKind.RParen) {
                    p_depth -= 1;
                    if (p_depth == 0) {
                        inner_end = t.span.start;
                        break;
                    }
                }
            }
            const content = p.internSlice(trimSlice(sourceSlice(p, inner_start, inner_end)))?;
            const asm_end = p.peekSpan().start;
            return p.pool.pushExpr(Expr{
                InlineAsm: InlineAsmExpr{ span: Span.new(span.start, asm_end), is_volatile: true, content: content },
            }) catch return ParseError.OutOfMemory;
        }
    }
    const is_packed_or_extern = std.mem.eql(u8, raw_sym, "packed") or std.mem.eql(u8, raw_sym, "extern");
    const is_anon_container = (is_packed_or_extern and (
        p.check(TokenKind.Struct) or p.check(TokenKind.Union) or p.check(TokenKind.Enum) or p.check(TokenKind.LParen)
    )) or (std.mem.eql(u8, raw_sym, "opaque") and (
        p.check(TokenKind.LBrace) or p.check(TokenKind.Struct) or p.check(TokenKind.Union)
    ));
    if (is_anon_container) {
        return parseRawBalancedContainer(p, span.start, span.end);
    }
    if (p.check(TokenKind.Colon) and p.checkAt(1, TokenKind.LBrace)) {
        * = p.bump()?;
        const blk = parseBlock(p)?;
        const sym = p.internToken(tok)?;
        const lbid = p.pool.pushLabeledBlock(LabeledBlockExpr{
            label: Ident.new(span, sym),
            block: blk,
        }) catch return ParseError.OutOfMemory;
        return p.pool.pushExpr(Expr{ LabeledBlock: lbid }) catch return ParseError.OutOfMemory;
    }
    if (p.check(TokenKind.Colon) and p.checkAt(1, TokenKind.While)) {
        * = p.bump()?;
        const w_start = (p.expect(TokenKind.While)?).start;
        const wid = parseWhileAfterKw(p, w_start)?;
        const sym = p.internToken(tok)?;
        p.pool.while_stmts.items[wid as usize].label = Ident.new(span, sym);
        let else_expr: ExprId = NO_NODE;
        if (p.check(TokenKind.Else)) {
            * = p.bump()?;
            if (p.check(TokenKind.LBrace)) {
                const blk = parseBlock(p)?;
                const lbid = p.pool.pushLabeledBlock(LabeledBlockExpr{ label: null, block: blk }) catch return ParseError.OutOfMemory;
                else_expr = p.pool.pushExpr(Expr{ LabeledBlock: lbid }) catch return ParseError.OutOfMemory;
            } else {
                else_expr = parseExpr(p)?;
            }
        }
        return p.pool.pushExpr(Expr{
            While: WhileExpr{ stmt: wid, else_expr: else_expr },
        }) catch return ParseError.OutOfMemory;
    }
    if ((std.mem.eql(u8, raw_sym, "Err") or std.mem.eql(u8, raw_sym, "err")) and p.check(TokenKind.LParen)) {
        * = p.bump()?;
        const inner = parseExpr(p)?;
        * = p.expect(TokenKind.RParen)?;
        return p.pool.pushExpr(Expr{ ErrWrap: inner }) catch return ParseError.OutOfMemory;
    }
    let sym_buf = OwnedBytes.init(p.alloc);
    sym_buf.appendSlice(raw_sym) catch return ParseError.OutOfMemory;
    if (isUpperTypeLike(raw_sym)) {
        if (p.check(TokenKind.Less)) {
            const snap = p.save();
            p.suppress_errors = true;
            * = p.bump() catch {};
            let depth: i32 = 1;
            let found_gt = false;
            while (!p.isAtEnd()) {
                const t = p.bump() catch break;
                if (t.kind == TokenKind.Less) {
                    depth += 1;
                } else if (t.kind == TokenKind.Greater) {
                    depth -= 1;
                    if (depth == 0) {
                        found_gt = true;
                        break;
                    }
                } else if (t.kind == TokenKind.Semicolon or t.kind == TokenKind.RBrace) {
                    break;
                }
            }
            const follow_ok = found_gt and (p.check(TokenKind.LBrace) or p.check(TokenKind.Dot));
            p.restore(snap);
            if (follow_ok) {
                * = p.bump()?;
                sym_buf.appendByte('<') catch return ParseError.OutOfMemory;
                let angle_depth: i32 = 1;
                let prev_end: u32? = null;
                while (angle_depth > 0 and !p.isAtEnd()) {
                    const t = p.bump()?;
                    if (t.kind == TokenKind.Less) {
                        angle_depth += 1;
                    } else if (t.kind == TokenKind.Greater) {
                        angle_depth -= 1;
                        if (angle_depth == 0) {
                            sym_buf.appendByte('>') catch return ParseError.OutOfMemory;
                            break;
                        }
                    }
                    if (pe := prev_end) {
                        if (t.span.start > pe) {
                            sym_buf.appendByte(' ') catch return ParseError.OutOfMemory;
                        }
                    }
                    sym_buf.appendSlice(sourceSlice(p, t.span.start, t.span.end)) catch return ParseError.OutOfMemory;
                    prev_end = t.span.end;
                }
            }
        }
        if (p.check(TokenKind.LBrace)) {
            * = p.bump()?;
            const fields = parseEnumInitBraceFields(p)?;
            const end = (p.expect(TokenKind.RBrace)?).end;
            const sym = p.internSlice(sym_buf.asSlice())?;
            const eid = p.pool.pushEnumInit(EnumInitExpr{
                span: Span.new(span.start, end),
                enum_name: Ident.new(span, sym),
                variant_name: Ident.new(span, StrRef.empty()),
                fields: fields,
                tuple_args: null,
            }) catch return ParseError.OutOfMemory;
            return p.pool.pushExpr(Expr{ EnumInit: eid }) catch return ParseError.OutOfMemory;
        }
    }
    if (raw_sym.len >= 1 and raw_sym[0] == '@' and !(raw_sym.len >= 2 and raw_sym[1] == '"')) {
        if (std.mem.eql(u8, raw_sym, "@is_beam") or std.mem.eql(u8, raw_sym, "@is_nest") or std.mem.eql(u8, raw_sym, "@build_profile")) {
            const sym = p.internToken(tok)?;
            return p.pool.pushExpr(Expr{ Ident: Ident.new(span, sym) }) catch return ParseError.OutOfMemory;
        }
        * = p.expect(TokenKind.LParen)?;
        let args = ManagedVec<u32>.init(p.alloc);
        while (!p.check(TokenKind.RParen) and !p.isAtEnd()) {
            const a = parseExprMinPrec(p, 0)?;
            args.push(a) catch return ParseError.OutOfMemory;
            if (p.check(TokenKind.Comma)) * = p.bump()?;
        }
        const end = (p.expect(TokenKind.RParen)?).end;
        if (std.mem.eql(u8, raw_sym, "@This") and args.len == 0 and p.check(TokenKind.LBrace)) {
            * = p.bump()?;
            const fields = parseEnumInitThisFields(p)?;
            const init_end = (p.expect(TokenKind.RBrace)?).end;
            const this_sym = p.internSlice("@This()")?;
            const eid = p.pool.pushEnumInit(EnumInitExpr{
                span: Span.new(span.start, init_end),
                enum_name: Ident.new(Span.new(span.start, end), this_sym),
                variant_name: Ident.new(Span.new(end, end), StrRef.empty()),
                fields: fields,
                tuple_args: null,
            }) catch return ParseError.OutOfMemory;
            return p.pool.pushExpr(Expr{ EnumInit: eid }) catch return ParseError.OutOfMemory;
        }
        const name_ref = p.internToken(tok)?;
        const arange = p.pool.pushIdList(args.asSlice()) catch return ParseError.OutOfMemory;
        return p.pool.pushExpr(Expr{
            Builtin: BuiltinCall{ span: Span.new(span.start, end), name: name_ref, args: arange },
        }) catch return ParseError.OutOfMemory;
    }
    if (std.mem.eql(u8, raw_sym, "comptime")) {
        const nk = p.peekKind();
        const is_delim = nk == TokenKind.Comma or nk == TokenKind.Semicolon or nk == TokenKind.RParen or
            nk == TokenKind.RBracket or nk == TokenKind.RBrace or nk == TokenKind.Colon or
            nk == TokenKind.Assign or nk == TokenKind.Dot or nk == TokenKind.Eof;
        if (!is_delim) {
            const inner = parseExprMinPrec(p, 4)?;
            const node = p.pool.getExpr(inner);
            switch (node) {
                .If iid => {
                    p.pool.if_exprs.items[iid as usize].is_comptime = true;
                    return inner;
                },
                else => {},
            }
            return p.pool.pushExpr(Expr{ ComptimeExpr: inner }) catch return ParseError.OutOfMemory;
        }
    }
    const sym = if (sym_buf.len == raw_sym.len) p.internToken(tok)? else p.internSlice(sym_buf.asSlice())?;
    return p.pool.pushExpr(Expr{ Ident: Ident.new(span, sym) }) catch return ParseError.OutOfMemory;
}
