// cpc_cp/src/parser/primary.cp
// Primary expression parser and lookahead predicates.
// Source parity: cpc/src/parser/primary.rs + mod.rs (is_match_expr_*, is_async_paren_arrow).

import std from "std";
import { OwnedBytes, ManagedVec } from "cap:col";
import { Span, NO_NODE } from "../span.cp";
import { Token, TokenKind, isContextualIdent } from "../token.cp";
import {
    StrRef, IdRange, Ident,
    ExprId, TypeId,
    Expr, Lit, CallExpr, MemberExpr, ZigEscapeExpr,
    ArrowExpr, ArrowBody, EnumInitExpr, BuiltinCall,
    CastExpr, BorrowExpr, IfExpr, LabeledBlockExpr,
    LabeledBreakExpr, SpanOptExpr, WhileExpr,
    TypeNode, ResultTypeNode, BorrowTypeNode, RawPtrType, TypeSpanExpr, FnType,
    Pattern
} from "../ast.cp";
import { Parser, ParseError } from "./state.cp";
import { parseType, parseTypePrimary } from "./types.cp";
import { parseBlock } from "./stmt.cp";
import { parseExpr, parsePostfixExpr } from "./expr.cp";
import { parseParams } from "./decl.cp";
import {
    isUpperTypeLike, sourceSlice, hasNewlineBetween, exprRightSpan,
    isTypeStartKind, isErrorTypeRhsStart, parseErrorTypeRhs
} from "./primary_util.cp";
import {
    parseEnumInitBraceFields, parseDelimitedExprList, parseObjectFields, parseArrowParams,
    parseRawBalancedContainer, parseRawQuestionZig, parseRawStarTypeZig,
    parseTemplateLiteral, parseRegexLiteral, parseBracketPrimary,
    parseMatchExpr, parseWhileAfterKw, parseAtExpr, parseIdentPrimary
} from "./primary_lit.cp";

// ============================================================================
// Lookahead Predicates (mod.rs parity)
// ============================================================================

pub fn isMatchExprAfterKw(p: *Parser, kw_span: Span): bool {
    const k = p.peekKind();
    const cannot_follow = match (k) {
        TokenKind.Eof,
        TokenKind.Semicolon,
        TokenKind.RParen,
        TokenKind.RBracket,
        TokenKind.RBrace,
        TokenKind.Comma,
        TokenKind.Colon,
        TokenKind.ColonAssign,
        TokenKind.Assign,
        TokenKind.PlusAssign,
        TokenKind.MinusAssign,
        TokenKind.StarAssign,
        TokenKind.SlashAssign,
        TokenKind.PercentAssign,
        TokenKind.AmpAssign,
        TokenKind.PipeAssign,
        TokenKind.CaretAssign,
        TokenKind.ShlAssign,
        TokenKind.ShrAssign,
        TokenKind.QuestionQuestionAssign,
        TokenKind.WrappingAddAssign,
        TokenKind.WrappingSubAssign,
        TokenKind.WrappingMulAssign,
        TokenKind.SaturatingAddAssign,
        TokenKind.SaturatingSubAssign,
        TokenKind.SaturatingMulAssign,
        TokenKind.SaturatingShlAssign,
        TokenKind.Eq,
        TokenKind.NotEq,
        TokenKind.Less,
        TokenKind.LessEq,
        TokenKind.Greater,
        TokenKind.GreaterEq,
        TokenKind.AmpAmp,
        TokenKind.PipePipe,
        TokenKind.QuestionQuestion,
        TokenKind.QuestionDot,
        TokenKind.DotQuestion,
        TokenKind.Question,
        TokenKind.Plus,
        TokenKind.PlusPlus,
        TokenKind.WrappingAdd,
        TokenKind.WrappingSub,
        TokenKind.WrappingMul,
        TokenKind.SaturatingAdd,
        TokenKind.SaturatingSub,
        TokenKind.SaturatingMul,
        TokenKind.SaturatingShl,
        TokenKind.Slash,
        TokenKind.Percent,
        TokenKind.Pipe,
        TokenKind.Caret,
        TokenKind.Shl,
        TokenKind.Shr,
        TokenKind.Pipeline,
        TokenKind.As,
        TokenKind.In,
        TokenKind.Of,
        TokenKind.Catch,
        TokenKind.DotDot,
        TokenKind.DotDotEq,
        TokenKind.DotDotDot,
        TokenKind.FatArrow,
        TokenKind.Arrow,
        TokenKind.Else,
        TokenKind.LBrace => true,
        else => false,
    };
    if (cannot_follow) return false;
    if (k == TokenKind.Dot and p.peekSpan().start == kw_span.end) {
        return false;
    }
    if (k == TokenKind.LParen) {
        const snap = p.save();
        p.suppress_errors = true;
        let depth: u32 = 0;
        while (!p.isAtEnd()) {
            const tok = p.bump() catch break;
            if (tok.kind == TokenKind.LParen) {
                depth += 1;
            } else if (tok.kind == TokenKind.RParen) {
                depth -= 1;
                if (depth == 0) break;
            }
        }
        if (depth == 0) {
            const nk = p.peekKind();
            p.restore(snap);
            if (nk == TokenKind.LBrace) return true;
            if (nk == TokenKind.Eof or nk == TokenKind.Semicolon or nk == TokenKind.RParen or
                nk == TokenKind.RBracket or nk == TokenKind.RBrace or nk == TokenKind.Comma or
                nk == TokenKind.Colon or nk == TokenKind.Assign or nk == TokenKind.Else) {
                return false;
            }
        } else {
            p.restore(snap);
        }
    }
    const snap = p.save();
    p.suppress_errors = true;
    const expr_ok = (parseExpr(p) catch NO_NODE) != NO_NODE;
    const has_lbrace = expr_ok and p.check(TokenKind.LBrace);
    p.restore(snap);
    return has_lbrace;
}

pub fn isMatchExprAtCurrent(p: *Parser): bool {
    const k = p.peekKind();
    if (k != TokenKind.Match and k != TokenKind.Switch) return false;
    const snap = p.save();
    p.suppress_errors = true;
    const kw = p.bump() catch {
        p.restore(snap);
        return false;
    };
    const res = isMatchExprAfterKw(p, kw.span);
    p.restore(snap);
    return res;
}

pub fn isAsyncParenArrow(p: *Parser): bool {
    if (!p.check(TokenKind.LParen)) return false;
    const snap = p.save();
    p.suppress_errors = true;
    let depth: u32 = 0;
    while (!p.isAtEnd()) {
        const tok = p.bump() catch break;
        if (tok.kind == TokenKind.LParen) {
            depth += 1;
        } else if (tok.kind == TokenKind.RParen) {
            depth -= 1;
            if (depth == 0) break;
        }
    }
    if (depth != 0) {
        p.restore(snap);
        return false;
    }
    if (p.check(TokenKind.Colon)) {
        * = p.bump() catch {};
        const ty_ok = (parseType(p) catch NO_NODE) != NO_NODE;
        if (!ty_ok) {
            p.restore(snap);
            return false;
        }
    }
    const is_arrow = p.check(TokenKind.FatArrow);
    p.restore(snap);
    return is_arrow;
}

// ============================================================================
// Main Primary Expression Parser (primary.rs 1:1 parity)
// ============================================================================

pub fn parsePrimary(p: *Parser): ParseError!ExprId {
    if (p.recursion_depth >= 64) {
        p.emitGeneric("maximum primary expression nesting depth exceeded", p.peekSpan())?;
        return ParseError.LimitExceeded;
    }
    p.recursion_depth += 1;
    const res = parsePrimaryInner(p) catch (e) {
        if (p.recursion_depth > 0) p.recursion_depth -= 1;
        return e;
    };
    if (p.recursion_depth > 0) p.recursion_depth -= 1;
    return res;
}

fn isPrimTypeToken(k: TokenKind): bool {
    return match (k) {
        TokenKind.U8, TokenKind.I8, TokenKind.U16, TokenKind.I16,
        TokenKind.U32, TokenKind.I32, TokenKind.U64, TokenKind.I64,
        TokenKind.U128, TokenKind.I128, TokenKind.USize, TokenKind.ISize,
        TokenKind.F32, TokenKind.F64, TokenKind.Bool, TokenKind.Void,
        TokenKind.String => true,
        else => false,
    };
}

fn primKeywordSym(k: TokenKind): []const u8 {
    return match (k) {
        TokenKind.U8 => "u8",
        TokenKind.I8 => "i8",
        TokenKind.U16 => "u16",
        TokenKind.I16 => "i16",
        TokenKind.U32 => "u32",
        TokenKind.I32 => "i32",
        TokenKind.U64 => "u64",
        TokenKind.I64 => "i64",
        TokenKind.U128 => "u128",
        TokenKind.I128 => "i128",
        TokenKind.USize => "usize",
        TokenKind.ISize => "isize",
        TokenKind.F32 => "f32",
        TokenKind.F64 => "f64",
        TokenKind.Bool => "bool",
        TokenKind.Void => "void",
        TokenKind.CStr => "cstr",
        TokenKind.Any => "anytype",
        else => "",
    };
}

fn contextualKwSym(k: TokenKind): []const u8 {
    return match (k) {
        TokenKind.From => "from",
        TokenKind.TypeKw => "type",
        TokenKind.Of => "of",
        TokenKind.In => "in",
        TokenKind.As => "as",
        TokenKind.Macro => "macro",
        TokenKind.Ref => "ref",
        TokenKind.Auto => "auto",
        TokenKind.Dyn => "dyn",
        TokenKind.Impl => "impl",
        TokenKind.Trait => "trait",
        TokenKind.Interface => "interface",
        TokenKind.Extends => "extends",
        TokenKind.Implements => "implements",
        else => "",
    };
}

fn parseDotPrimary(p: *Parser, span: Span): ParseError!ExprId {
    if (p.check(TokenKind.LBrace)) {
        * = p.bump()?;
        const fields = parseObjectFields(p, true)?;
        return p.pool.pushExpr(Expr{ Object: fields }) catch return ParseError.OutOfMemory;
    }
    if (p.in_pipeline_rhs > 0) {
        const nk = p.peekKind();
        const is_member_prop = nk == TokenKind.Ident or nk == TokenKind.ErrorKw or nk == TokenKind.Auto or
            (isContextualIdent(nk) and p.peekSpan().start == span.end);
        if (is_member_prop) {
            const prop = p.parseMemberIdent()?;
            const ptxt = p.pool.identText(p.source, prop);
            if (isUpperTypeLike(ptxt) and p.check(TokenKind.LBrace)) {
                * = p.bump()?;
                const fields = parseEnumInitBraceFields(p)?;
                const end = (p.expect(TokenKind.RBrace)?).end;
                const eid = p.pool.pushEnumInit(EnumInitExpr{
                    span: Span.new(span.start, end),
                    enum_name: Ident.new(span, StrRef.empty()),
                    variant_name: prop,
                    fields: fields,
                    tuple_args: null,
                }) catch return ParseError.OutOfMemory;
                return p.pool.pushExpr(Expr{ EnumInit: eid }) catch return ParseError.OutOfMemory;
            }
            const ph = p.pool.pushExpr(Expr{ PipePlaceholder: span }) catch return ParseError.OutOfMemory;
            const mid = p.pool.pushMemberExpr(MemberExpr{
                span: Span.new(span.start, prop.span.end),
                obj: ph,
                prop: prop,
            }) catch return ParseError.OutOfMemory;
            return p.pool.pushExpr(Expr{ Member: mid }) catch return ParseError.OutOfMemory;
        }
        return p.pool.pushExpr(Expr{ PipePlaceholder: span }) catch return ParseError.OutOfMemory;
    }
    if (isContextualIdent(p.peekKind()) or p.check(TokenKind.ErrorKw)) {
        const variant_name = p.parseMemberIdent()?;
        let fields: IdRange? = null;
        let tuple_args: IdRange? = null;
        let end = variant_name.span.end;
        if (p.check(TokenKind.LBrace)) {
            * = p.bump()?;
            fields = parseEnumInitBraceFields(p)?;
            end = (p.expect(TokenKind.RBrace)?).end;
        } else if (p.check(TokenKind.LBracket)) {
            * = p.bump()?;
            tuple_args = parseDelimitedExprList(p, TokenKind.RBracket)?;
            end = (p.expect(TokenKind.RBracket)?).end;
        } else if (p.check(TokenKind.LParen)) {
            * = p.bump()?;
            tuple_args = parseDelimitedExprList(p, TokenKind.RParen)?;
            end = (p.expect(TokenKind.RParen)?).end;
        }
        const eid = p.pool.pushEnumInit(EnumInitExpr{
            span: Span.new(span.start, end),
            enum_name: Ident.new(span, StrRef.empty()),
            variant_name: variant_name,
            fields: fields,
            tuple_args: tuple_args,
        }) catch return ParseError.OutOfMemory;
        return p.pool.pushExpr(Expr{ EnumInit: eid }) catch return ParseError.OutOfMemory;
    }
    p.emitGeneric("Pipeline placeholder '.' can only be used on the right-hand side of a pipeline ('|>') operator", span)?;
    return ParseError.SyntaxError;
}

fn parseErrorKwPrimary(p: *Parser, span: Span): ParseError!ExprId {
    const text = sourceSlice(p, span.start, span.end);
    if (p.check(TokenKind.LParen)) {
        * = p.bump()?;
        const first = parseExpr(p)?;
        if (p.check(TokenKind.Comma)) {
            * = p.bump()?;
            const second = parseExpr(p)?;
            * = p.expect(TokenKind.RParen)?;
            const err_sym = p.internSlice("Err")?;
            const init_sym = p.internSlice("init")?;
            const obj = p.pool.pushExpr(Expr{ Ident: Ident.new(span, err_sym) }) catch return ParseError.OutOfMemory;
            const mid = p.pool.pushMemberExpr(MemberExpr{
                span: span,
                obj: obj,
                prop: Ident.new(span, init_sym),
            }) catch return ParseError.OutOfMemory;
            const callee = p.pool.pushExpr(Expr{ Member: mid }) catch return ParseError.OutOfMemory;
            const pair: [u32; 2] = [first, second];
            const args = p.pool.pushIdList(&pair) catch return ParseError.OutOfMemory;
            const call_id = p.pool.pushExpr(Expr{
                Call: CallExpr{ span: Span.new(span.start, p.peekSpan().start), callee: callee, args: args, is_comptime: false },
            }) catch return ParseError.OutOfMemory;
            return p.pool.pushExpr(Expr{ ErrWrap: call_id }) catch return ParseError.OutOfMemory;
        }
        * = p.expect(TokenKind.RParen)?;
        return p.pool.pushExpr(Expr{ ErrWrap: first }) catch return ParseError.OutOfMemory;
    }
    if (((std.mem.eql(u8, text, "packed") or std.mem.eql(u8, text, "extern")) and
        (p.check(TokenKind.Struct) or p.check(TokenKind.Union) or p.check(TokenKind.Enum))) or
        (std.mem.eql(u8, text, "error") and p.check(TokenKind.LBrace))) {
        return parseRawBalancedContainer(p, span.start, span.end);
    }
    const is_err_lit = (std.mem.eql(u8, text, "err") or std.mem.eql(u8, text, "error")) and
        p.check(TokenKind.Dot) and p.checkAt(1, TokenKind.Ident) and
        isUpperTypeLike(p.tokenText(p.peekAt(1)));
    if (is_err_lit) {
        const sym = p.internSlice("error")?;
        return p.pool.pushExpr(Expr{ Ident: Ident.new(span, sym) }) catch return ParseError.OutOfMemory;
    }
    const sym = StrRef.fromSource(span.start, span.len());
    if (isUpperTypeLike(text) and p.check(TokenKind.LBrace)) {
        * = p.bump()?;
        const fields = parseEnumInitBraceFields(p)?;
        const end = (p.expect(TokenKind.RBrace)?).end;
        const eid = p.pool.pushEnumInit(EnumInitExpr{
            span: Span.new(span.start, end),
            enum_name: Ident.new(span, sym),
            variant_name: Ident.empty(),
            fields: fields,
            tuple_args: null,
        }) catch return ParseError.OutOfMemory;
        return p.pool.pushExpr(Expr{ EnumInit: eid }) catch return ParseError.OutOfMemory;
    }
    return p.pool.pushExpr(Expr{ Ident: Ident.new(span, sym) }) catch return ParseError.OutOfMemory;
}

fn parseStarPrimary(p: *Parser, span: Span): ParseError!ExprId {
    if (p.in_pipeline_rhs > 0) {
        const nk = p.peekKind();
        if (nk == TokenKind.Comma or nk == TokenKind.RParen or nk == TokenKind.RBracket or
            nk == TokenKind.RBrace or nk == TokenKind.Semicolon or nk == TokenKind.Pipe or nk == TokenKind.Eof) {
            return p.pool.pushExpr(Expr{ PipePlaceholder: span }) catch return ParseError.OutOfMemory;
        }
    }
    if (p.check(TokenKind.Const) or p.check(TokenKind.Fn)) {
        return parseRawStarTypeZig(p, span.start, span.end);
    }
    let depth: usize = 1;
    while (p.check(TokenKind.Star)) {
        * = p.bump()?;
        depth += 1;
    }
    if (p.check(TokenKind.Bang)) {
        const nk = p.peekKindAt(1);
        if (nk == TokenKind.Comma or nk == TokenKind.RParen or nk == TokenKind.RBracket or
            nk == TokenKind.RBrace or nk == TokenKind.Semicolon or nk == TokenKind.Question or
            nk == TokenKind.Eq or nk == TokenKind.NotEq or nk == TokenKind.Eof) {
            let end = (p.bump()?).span.end;
            const any_ty = p.pool.pushType(TypeNode.Any) catch return ParseError.OutOfMemory;
            let ty = p.pool.pushType(TypeNode{ RawPtr: RawPtrType{ inner: any_ty, depth: depth } }) catch return ParseError.OutOfMemory;
            if (p.check(TokenKind.Question)) {
                end = (p.bump()?).span.end;
                ty = p.pool.pushType(TypeNode{ Optional: ty }) catch return ParseError.OutOfMemory;
            }
            return p.pool.pushExpr(Expr{ TypeVal: TypeSpanExpr{ span: Span.new(span.start, end), target_ty: ty } }) catch return ParseError.OutOfMemory;
        }
    }
    if (isPrimTypeToken(p.peekKind()) and !p.checkAt(1, TokenKind.LParen)) {
        const inner_is_paren = p.check(TokenKind.LParen);
        const inner = parseTypePrimary(p)?;
        let ty = inner;
        let has_unparen_opt = false;
        if (!inner_is_paren) {
            const node = p.pool.getType(inner);
            switch (node) {
                .Optional oi => {
                    ty = oi;
                    has_unparen_opt = true;
                },
                else => {},
            }
        }
        const end = p.peekSpan().end;
        let d: usize = 0;
        while (d < depth) : (d += 1) {
            ty = p.pool.pushType(TypeNode{
                BorrowType: BorrowTypeNode{ inner: ty, is_mut: true, lifetimes: IdRange.empty() },
            }) catch return ParseError.OutOfMemory;
        }
        if (has_unparen_opt) {
            ty = p.pool.pushType(TypeNode{ Optional: ty }) catch return ParseError.OutOfMemory;
        }
        return p.pool.pushExpr(Expr{ TypeVal: TypeSpanExpr{ span: Span.new(span.start, end), target_ty: ty } }) catch return ParseError.OutOfMemory;
    }
    const inner = parsePostfixExpr(p)?;
    if (p.check(TokenKind.Bang)) {
        let end = (p.bump()?).span.end;
        let is_opt = false;
        if (p.check(TokenKind.Question)) {
            end = (p.bump()?).span.end;
            is_opt = true;
        }
        const any_ty = p.pool.pushType(TypeNode.Any) catch return ParseError.OutOfMemory;
        let target_ty = p.pool.pushType(TypeNode{ RawPtr: RawPtrType{ inner: any_ty, depth: depth } }) catch return ParseError.OutOfMemory;
        if (is_opt) {
            target_ty = p.pool.pushType(TypeNode{ Optional: target_ty }) catch return ParseError.OutOfMemory;
        }
        const brw = p.pool.pushExpr(Expr{ Borrow: BorrowExpr{ expr: inner, is_mut: true } }) catch return ParseError.OutOfMemory;
        return p.pool.pushExpr(Expr{
            Cast: CastExpr{ span: Span.new(span.start, end), expr: brw, target_ty: target_ty },
        }) catch return ParseError.OutOfMemory;
    }
    if (p.check(TokenKind.Question) and p.checkAt(1, TokenKind.Bang)) {
        * = p.bump()?;
        const end = (p.bump()?).span.end;
        const any_ty = p.pool.pushType(TypeNode.Any) catch return ParseError.OutOfMemory;
        const rp = p.pool.pushType(TypeNode{ RawPtr: RawPtrType{ inner: any_ty, depth: depth } }) catch return ParseError.OutOfMemory;
        const target_ty = p.pool.pushType(TypeNode{ Optional: rp }) catch return ParseError.OutOfMemory;
        const brw = p.pool.pushExpr(Expr{ Borrow: BorrowExpr{ expr: inner, is_mut: true } }) catch return ParseError.OutOfMemory;
        return p.pool.pushExpr(Expr{
            Cast: CastExpr{ span: Span.new(span.start, end), expr: brw, target_ty: target_ty },
        }) catch return ParseError.OutOfMemory;
    }
    return p.pool.pushExpr(Expr{ Borrow: BorrowExpr{ expr: inner, is_mut: true } }) catch return ParseError.OutOfMemory;
}

fn parseFnClosureOrType(p: *Parser, span: Span, is_async: bool): ParseError!ExprId {
    const param_range = parseParams(p)?;
    let ret_ty: TypeId = NO_NODE;
    if (p.check(TokenKind.Bang)) {
        * = p.bump()?;
        const vty = p.pool.pushType(TypeNode.Void) catch return ParseError.OutOfMemory;
        if (isErrorTypeRhsStart(p)) {
            const err_ty = parseErrorTypeRhs(p)?;
            ret_ty = p.pool.pushType(TypeNode{
                ResultType: ResultTypeNode{ ok_ty: vty, err_ty: err_ty },
            }) catch return ParseError.OutOfMemory;
        } else {
            ret_ty = p.pool.pushType(TypeNode{ ErrorUnion: vty }) catch return ParseError.OutOfMemory;
        }
    } else if (p.check(TokenKind.Colon) or p.check(TokenKind.Arrow)) {
        * = p.bump()?;
        ret_ty = parseType(p)?;
    } else if (!is_async and isTypeStartKind(p.peekKind()) and !p.check(TokenKind.LBrace) and !p.check(TokenKind.Semicolon)) {
        ret_ty = parseType(p)?;
    }
    if (!is_async and !p.check(TokenKind.LBrace)) {
        const end_idx = p.peekSpan().start;
        if (ret_ty != NO_NODE) {
            const pids = p.pool.getIdSlice(param_range);
            let ptys = ManagedVec<u32>.init(p.alloc);
            let i: usize = 0;
            while (i < pids.len) : (i += 1) {
                const prm = p.pool.getParam(pids[i]);
                ptys.push(prm.ty) catch return ParseError.OutOfMemory;
            }
            const trange = p.pool.pushIdList(ptys.asSlice()) catch return ParseError.OutOfMemory;
            const fn_ty = p.pool.pushType(TypeNode{ Fn: FnType{ params: trange, ret: ret_ty } }) catch return ParseError.OutOfMemory;
            return p.pool.pushExpr(Expr{ TypeVal: TypeSpanExpr{ span: Span.new(span.start, end_idx), target_ty: fn_ty } }) catch return ParseError.OutOfMemory;
        }
        const raw = sourceSlice(p, span.start, end_idx);
        const sref = p.internSlice(raw)?;
        return p.pool.pushExpr(Expr{ Zig: ZigEscapeExpr{ span: Span.new(span.start, end_idx), code: sref } }) catch return ParseError.OutOfMemory;
    }
    const blk = parseBlock(p)?;
    const pids = p.pool.getIdSlice(param_range);
    let pat_ids = ManagedVec<u32>.init(p.alloc);
    let i: usize = 0;
    while (i < pids.len) : (i += 1) {
        const prm = p.pool.getParam(pids[i]);
        const pat = p.pool.pushPattern(Pattern{ Ident: prm.ident }) catch return ParseError.OutOfMemory;
        pat_ids.push(pat) catch return ParseError.OutOfMemory;
    }
    const pat_range = p.pool.pushIdList(pat_ids.asSlice()) catch return ParseError.OutOfMemory;
    const aid = p.pool.pushArrowExpr(ArrowExpr{
        span: Span.new(span.start, blk.span.end),
        is_async: is_async,
        params: pat_range,
        return_type: ret_ty,
        body: ArrowBody{ Block: blk },
    }) catch return ParseError.OutOfMemory;
    return p.pool.pushExpr(Expr{ Arrow: aid }) catch return ParseError.OutOfMemory;
}

fn parseIfExprPrimary(p: *Parser, span: Span): ParseError!ExprId {
    * = p.expect(TokenKind.LParen)?;
    let is_comptime = false;
    if (p.check(TokenKind.Ident) and std.mem.eql(u8, p.tokenText(p.peek()), "comptime")) {
        * = p.bump()?;
        is_comptime = true;
    }
    let capture: Ident? = null;
    let is_ptr_capture = false;
    if ((p.check(TokenKind.Star) or p.check(TokenKind.Mut)) and isContextualIdent(p.peekKindAt(1))) {
        const snap = p.save();
        p.suppress_errors = true;
        * = p.bump() catch {};
        const cid = p.parseIdent() catch null;
        if (cid != null and p.check(TokenKind.ColonAssign)) {
            p.restore(snap);
            * = p.bump()?;
            capture = p.parseIdent()?;
            * = p.expect(TokenKind.ColonAssign)?;
            is_ptr_capture = true;
        } else {
            p.restore(snap);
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
            "Zig-style '|capture|' syntax is abolished in 'if' expression",
            Span.new(p_start.start, p_end.end),
            "trailing '|v|' capture after parentheses is Zig syntax and is abolished in CP.",
            "in CP, optional/error unwrapping uses ':=' inside parentheses.",
            "use 'if (v := expr) ...'",
        )?;
        capture = cap_id;
    }
    let cons: ExprId = NO_NODE;
    if (p.check(TokenKind.LBrace)) {
        const blk = parseBlock(p)?;
        const lbid = p.pool.pushLabeledBlock(LabeledBlockExpr{ label: null, block: blk }) catch return ParseError.OutOfMemory;
        cons = p.pool.pushExpr(Expr{ LabeledBlock: lbid }) catch return ParseError.OutOfMemory;
    } else {
        cons = parseExpr(p)?;
    }
    let alt: ExprId = NO_NODE;
    if (p.check(TokenKind.Else)) {
        * = p.bump()?;
        if (p.check(TokenKind.LBrace)) {
            const blk = parseBlock(p)?;
            const lbid = p.pool.pushLabeledBlock(LabeledBlockExpr{ label: null, block: blk }) catch return ParseError.OutOfMemory;
            alt = p.pool.pushExpr(Expr{ LabeledBlock: lbid }) catch return ParseError.OutOfMemory;
        } else {
            alt = parseExpr(p)?;
        }
    }
    const end = if (alt != NO_NODE) exprRightSpan(p, alt).end else exprRightSpan(p, cons).end;
    const iid = p.pool.pushIfExpr(IfExpr{
        span: Span.new(span.start, end),
        cond: cond,
        cons: cons,
        alt: alt,
        is_comptime: is_comptime,
        capture: capture,
        is_ptr_capture: is_ptr_capture,
    }) catch return ParseError.OutOfMemory;
    return p.pool.pushExpr(Expr{ If: iid }) catch return ParseError.OutOfMemory;
}

fn parsePrimaryInner(p: *Parser): ParseError!ExprId {
    if (p.isAtEnd()) {
        p.emitEndOfInput()?;
        return ParseError.EndOfInput;
    }
    const tok = p.bump()?;
    const span = tok.span;
    const k = tok.kind;
    if (k == TokenKind.Try) {
        const inner = parsePostfixExpr(p)?;
        return p.pool.pushExpr(Expr{ Question: inner }) catch return ParseError.OutOfMemory;
    }
    if (k == TokenKind.Undefined) {
        return p.pool.pushExpr(Expr{ Lit: Lit.Undefined }) catch return ParseError.OutOfMemory;
    }
    if (k == TokenKind.Null) {
        return p.pool.pushExpr(Expr{ Lit: Lit.Null }) catch return ParseError.OutOfMemory;
    }
    if (k == TokenKind.Minus) {
        if (p.check(TokenKind.IntLiteral)) {
            const ntok = p.bump()?;
            return p.pool.pushExpr(Expr{ Lit: Lit{ Int: -ntok.int_val } }) catch return ParseError.OutOfMemory;
        }
        if (p.check(TokenKind.FloatLiteral)) {
            const ftok = p.bump()?;
            return p.pool.pushExpr(Expr{ Lit: Lit{ Float: -ftok.float_val } }) catch return ParseError.OutOfMemory;
        }
        const inner = parsePostfixExpr(p)?;
        return p.pool.pushExpr(Expr{ Neg: inner }) catch return ParseError.OutOfMemory;
    }
    if (k == TokenKind.Dot) {
        return parseDotPrimary(p, span);
    }
    if (k == TokenKind.Meta) {
        const sym = p.internSlice("meta")?;
        return p.pool.pushExpr(Expr{ Ident: Ident.new(span, sym) }) catch return ParseError.OutOfMemory;
    }
    if (k == TokenKind.Super) {
        const sym = p.internSlice("super")?;
        return p.pool.pushExpr(Expr{ Ident: Ident.new(span, sym) }) catch return ParseError.OutOfMemory;
    }
    if (k == TokenKind.String) {
        const sym = p.internSlice("string")?;
        return p.pool.pushExpr(Expr{ Ident: Ident.new(span, sym) }) catch return ParseError.OutOfMemory;
    }
    if (k == TokenKind.ErrorKw) {
        return parseErrorKwPrimary(p, span);
    }
    if (k == TokenKind.Unsafe) {
        const blk = parseBlock(p)?;
        return p.pool.pushExpr(Expr{ Unsafe: blk }) catch return ParseError.OutOfMemory;
    }
    if (k == TokenKind.Arena) {
        if (p.check(TokenKind.LBrace)) {
            const blk = parseBlock(p)?;
            return p.pool.pushExpr(Expr{ Arena: blk }) catch return ParseError.OutOfMemory;
        }
        const sym = p.internSlice("arena")?;
        return p.pool.pushExpr(Expr{ Ident: Ident.new(span, sym) }) catch return ParseError.OutOfMemory;
    }
    if (k == TokenKind.ZigEscape) {
        if (p.check(TokenKind.LBrace)) {
            const code = p.consumeRawBracedBlock()?;
            const end = p.prev_token_end;
            return p.pool.pushExpr(Expr{
                Zig: ZigEscapeExpr{ span: Span.new(span.start, end), code: code },
            }) catch return ParseError.OutOfMemory;
        }
        const sym = p.internSlice("zig")?;
        return p.pool.pushExpr(Expr{ Ident: Ident.new(span, sym) }) catch return ParseError.OutOfMemory;
    }
    if (k == TokenKind.Question) {
        return parseRawQuestionZig(p, span.start, span.end);
    }
    if (k == TokenKind.Struct or k == TokenKind.Union or k == TokenKind.Enum) {
        return parseRawBalancedContainer(p, span.start, span.end);
    }
    if (k == TokenKind.Star) {
        return parseStarPrimary(p, span);
    }
    if (k == TokenKind.Bang) {
        const inner = parsePostfixExpr(p)?;
        const not_sym = p.internSlice("@not")?;
        const single: [u32; 1] = [inner];
        const args = p.pool.pushIdList(&single) catch return ParseError.OutOfMemory;
        return p.pool.pushExpr(Expr{
            Builtin: BuiltinCall{ span: span, name: not_sym, args: args },
        }) catch return ParseError.OutOfMemory;
    }
    if (k == TokenKind.Tilde) {
        const inner = parsePostfixExpr(p)?;
        return p.pool.pushExpr(Expr{ BitNot: inner }) catch return ParseError.OutOfMemory;
    }
    const psym = primKeywordSym(k);
    if (psym.len > 0) {
        const sym = p.internSlice(psym)?;
        return p.pool.pushExpr(Expr{ Ident: Ident.new(span, sym) }) catch return ParseError.OutOfMemory;
    }
    if (k == TokenKind.Ident) {
        return parseIdentPrimary(p, tok);
    }
    if (k == TokenKind.At) {
        return parseAtExpr(p, span);
    }
    if (k == TokenKind.Match or k == TokenKind.Switch) {
        if (isMatchExprAfterKw(p, span)) {
            const mid = parseMatchExpr(p)?;
            return p.pool.pushExpr(Expr{ Match: mid }) catch return ParseError.OutOfMemory;
        }
        const sym = p.internSlice(if (k == TokenKind.Match) "match" else "switch")?;
        return p.pool.pushExpr(Expr{ Ident: Ident.new(span, sym) }) catch return ParseError.OutOfMemory;
    }
    if (k == TokenKind.Fn) {
        return parseFnClosureOrType(p, span, false);
    }
    if (k == TokenKind.LParen) {
        if (p.check(TokenKind.LBrace)) {
            const blk = parseBlock(p)?;
            * = p.expect(TokenKind.RParen)?;
            const lbid = p.pool.pushLabeledBlock(LabeledBlockExpr{ label: null, block: blk }) catch return ParseError.OutOfMemory;
            return p.pool.pushExpr(Expr{ LabeledBlock: lbid }) catch return ParseError.OutOfMemory;
        }
        const snap = p.save();
        p.suppress_errors = true;
        const ap_opt: IdRange? = parseArrowParams(p) catch null;
        if (params := ap_opt) {
            let ret_ty: TypeId = NO_NODE;
            if (p.check(TokenKind.Colon)) {
                * = p.bump() catch {};
                ret_ty = parseType(p) catch NO_NODE;
            }
            if (p.check(TokenKind.FatArrow)) {
                p.suppress_errors = snap.suppress_errors;
                * = p.bump()?;
                let body = ArrowBody{ Expr: NO_NODE };
                if (p.check(TokenKind.LBrace)) {
                    body = ArrowBody{ Block: parseBlock(p)? };
                } else {
                    body = ArrowBody{ Expr: parseExpr(p)? };
                }
                const aid = p.pool.pushArrowExpr(ArrowExpr{
                    span: Span.new(span.start, p.peekSpan().end),
                    is_async: false,
                    params: params,
                    return_type: ret_ty,
                    body: body,
                }) catch return ParseError.OutOfMemory;
                return p.pool.pushExpr(Expr{ Arrow: aid }) catch return ParseError.OutOfMemory;
            }
        }
        p.restore(snap);
        const expr = parseExpr(p)?;
        * = p.expect(TokenKind.RParen)?;
        return expr;
    }
    if (k == TokenKind.Async) {
        if (p.check(TokenKind.Fn)) {
            * = p.bump()?;
            return parseFnClosureOrType(p, span, true);
        }
        if (p.check(TokenKind.LParen) and isAsyncParenArrow(p)) {
            * = p.bump()?;
            const params = parseArrowParams(p)?;
            let ret_ty: TypeId = NO_NODE;
            if (p.check(TokenKind.Colon)) {
                * = p.bump()?;
                ret_ty = parseType(p)?;
            }
            * = p.expect(TokenKind.FatArrow)?;
            let body = ArrowBody{ Expr: NO_NODE };
            if (p.check(TokenKind.LBrace)) {
                body = ArrowBody{ Block: parseBlock(p)? };
            } else {
                body = ArrowBody{ Expr: parseExpr(p)? };
            }
            const aid = p.pool.pushArrowExpr(ArrowExpr{
                span: Span.new(span.start, p.peekSpan().end),
                is_async: true,
                params: params,
                return_type: ret_ty,
                body: body,
            }) catch return ParseError.OutOfMemory;
            return p.pool.pushExpr(Expr{ Arrow: aid }) catch return ParseError.OutOfMemory;
        }
        if (isContextualIdent(p.peekKind()) and p.checkAt(1, TokenKind.FatArrow)) {
            const id = p.parseIdent()?;
            * = p.expect(TokenKind.FatArrow)?;
            let body = ArrowBody{ Expr: NO_NODE };
            if (p.check(TokenKind.LBrace)) {
                body = ArrowBody{ Block: parseBlock(p)? };
            } else {
                body = ArrowBody{ Expr: parseExpr(p)? };
            }
            const pat_id = p.pool.pushPattern(Pattern{ Ident: id }) catch return ParseError.OutOfMemory;
            const single: [u32; 1] = [pat_id];
            const prange = p.pool.pushIdList(&single) catch return ParseError.OutOfMemory;
            const aid = p.pool.pushArrowExpr(ArrowExpr{
                span: Span.new(span.start, p.peekSpan().end),
                is_async: true,
                params: prange,
                return_type: NO_NODE,
                body: body,
            }) catch return ParseError.OutOfMemory;
            return p.pool.pushExpr(Expr{ Arrow: aid }) catch return ParseError.OutOfMemory;
        }
        const sym = p.internSlice("async")?;
        return p.pool.pushExpr(Expr{ Ident: Ident.new(span, sym) }) catch return ParseError.OutOfMemory;
    }
    if (k == TokenKind.HashLBrace) {
        const fields = parseObjectFields(p, false)?;
        return p.pool.pushExpr(Expr{ Dict: fields }) catch return ParseError.OutOfMemory;
    }
    if (k == TokenKind.LBrace) {
        const fields = parseObjectFields(p, false)?;
        return p.pool.pushExpr(Expr{ Object: fields }) catch return ParseError.OutOfMemory;
    }
    if (k == TokenKind.Await) {
        const expr = parseExpr(p)?;
        return p.pool.pushExpr(Expr{ Await: expr }) catch return ParseError.OutOfMemory;
    }
    if (k == TokenKind.Move) {
        const expr = parsePostfixExpr(p)?;
        return p.pool.pushExpr(Expr{ Move: expr }) catch return ParseError.OutOfMemory;
    }
    if (k == TokenKind.Own) {
        const nk = p.peekKind();
        const is_prefix = nk == TokenKind.Ident or nk == TokenKind.New or nk == TokenKind.LBrace or
            nk == TokenKind.HashLBrace or nk == TokenKind.Ampersand or nk == TokenKind.At or
            nk == TokenKind.Await or nk == TokenKind.Move or nk == TokenKind.Own or
            ((nk == TokenKind.LParen or nk == TokenKind.LBracket) and p.peekSpan().start > span.end);
        if (is_prefix) {
            const expr = parsePostfixExpr(p)?;
            return p.pool.pushExpr(Expr{ Move: expr }) catch return ParseError.OutOfMemory;
        }
        const sym = p.internSlice("own")?;
        return p.pool.pushExpr(Expr{ Ident: Ident.new(span, sym) }) catch return ParseError.OutOfMemory;
    }
    if (k == TokenKind.Ampersand) {
        let is_mut = false;
        if (p.check(TokenKind.Mut)) {
            * = p.bump()?;
            is_mut = true;
        }
        const expr = parsePostfixExpr(p)?;
        if (p.check(TokenKind.Bang)) {
            let end = (p.bump()?).span.end;
            let is_opt = false;
            if (p.check(TokenKind.Question)) {
                end = (p.bump()?).span.end;
                is_opt = true;
            }
            const any_ty = p.pool.pushType(TypeNode.Any) catch return ParseError.OutOfMemory;
            let target_ty = p.pool.pushType(TypeNode{ RawPtr: RawPtrType{ inner: any_ty, depth: 1 } }) catch return ParseError.OutOfMemory;
            if (is_opt) {
                target_ty = p.pool.pushType(TypeNode{ Optional: target_ty }) catch return ParseError.OutOfMemory;
            }
            const brw = p.pool.pushExpr(Expr{ Borrow: BorrowExpr{ expr: expr, is_mut: is_mut } }) catch return ParseError.OutOfMemory;
            return p.pool.pushExpr(Expr{
                Cast: CastExpr{ span: Span.new(span.start, end), expr: brw, target_ty: target_ty },
            }) catch return ParseError.OutOfMemory;
        }
        if (p.check(TokenKind.Question) and p.checkAt(1, TokenKind.Bang)) {
            * = p.bump()?;
            const end = (p.bump()?).span.end;
            const any_ty = p.pool.pushType(TypeNode.Any) catch return ParseError.OutOfMemory;
            const rp = p.pool.pushType(TypeNode{ RawPtr: RawPtrType{ inner: any_ty, depth: 1 } }) catch return ParseError.OutOfMemory;
            const target_ty = p.pool.pushType(TypeNode{ Optional: rp }) catch return ParseError.OutOfMemory;
            const brw = p.pool.pushExpr(Expr{ Borrow: BorrowExpr{ expr: expr, is_mut: is_mut } }) catch return ParseError.OutOfMemory;
            return p.pool.pushExpr(Expr{
                Cast: CastExpr{ span: Span.new(span.start, end), expr: brw, target_ty: target_ty },
            }) catch return ParseError.OutOfMemory;
        }
        return p.pool.pushExpr(Expr{ Borrow: BorrowExpr{ expr: expr, is_mut: is_mut } }) catch return ParseError.OutOfMemory;
    }
    if (k == TokenKind.IntLiteral) {
        return p.pool.pushExpr(Expr{ Lit: Lit{ Int: tok.int_val } }) catch return ParseError.OutOfMemory;
    }
    if (k == TokenKind.FloatLiteral) {
        return p.pool.pushExpr(Expr{ Lit: Lit{ Float: tok.float_val } }) catch return ParseError.OutOfMemory;
    }
    if (k == TokenKind.StringLiteral) {
        const sref = p.internToken(tok)?;
        return p.pool.pushExpr(Expr{ Lit: Lit{ Str: sref } }) catch return ParseError.OutOfMemory;
    }
    if (k == TokenKind.TemplateStringRaw) {
        return parseTemplateLiteral(p, tok);
    }
    if (k == TokenKind.New) {
        if (!p.check(TokenKind.Ident)) {
            const sym = p.internSlice("new")?;
            return p.pool.pushExpr(Expr{ Ident: Ident.new(span, sym) }) catch return ParseError.OutOfMemory;
        }
        const callee_id = parsePrimary(p)?;
        const cnode = p.pool.getExpr(callee_id);
        switch (cnode) {
            .Ident id => {
                let final_id = id;
                if (p.check(TokenKind.Less)) {
                    * = p.bump()?;
                    let buf = OwnedBytes.init(p.alloc);
                    buf.appendSlice(p.pool.identText(p.source, id)) catch return ParseError.OutOfMemory;
                    buf.appendByte('<') catch return ParseError.OutOfMemory;
                    let depth: i32 = 1;
                    let prev_end: u32? = null;
                    while (depth > 0 and !p.isAtEnd()) {
                        const t = p.bump()?;
                        if (t.kind == TokenKind.Less) {
                            depth += 1;
                        } else if (t.kind == TokenKind.Greater) {
                            depth -= 1;
                            if (depth == 0) {
                                buf.appendByte('>') catch return ParseError.OutOfMemory;
                                break;
                            }
                        }
                        if (pe := prev_end) {
                            if (t.span.start > pe) buf.appendByte(' ') catch return ParseError.OutOfMemory;
                        }
                        buf.appendSlice(sourceSlice(p, t.span.start, t.span.end)) catch return ParseError.OutOfMemory;
                        prev_end = t.span.end;
                    }
                    const sym = p.internSlice(buf.asSlice())?;
                    final_id = Ident.new(id.span, sym);
                }
                * = p.expect(TokenKind.LParen)?;
                const args = parseDelimitedExprList(p, TokenKind.RParen)?;
                const end = (p.expect(TokenKind.RParen)?).end;
                const final_callee = p.pool.pushExpr(Expr{ Ident: final_id }) catch return ParseError.OutOfMemory;
                return p.pool.pushExpr(Expr{
                    New: CallExpr{ span: Span.new(span.start, end), callee: final_callee, args: args, is_comptime: false },
                }) catch return ParseError.OutOfMemory;
            },
            else => {
                p.emitUnexpected(TokenKind.New, span)?;
                return ParseError.SyntaxError;
            },
        }
    }
    if (k == TokenKind.LBracket) {
        return parseBracketPrimary(p, span);
    }
    if (k == TokenKind.Continue) {
        return p.pool.pushExpr(Expr{ Continue: span }) catch return ParseError.OutOfMemory;
    }
    if (k == TokenKind.Break) {
        if (p.check(TokenKind.Colon)) {
            * = p.bump()?;
            const label = p.parseIdent()?;
            const nk = p.peekKind();
            const is_term = nk == TokenKind.Semicolon or nk == TokenKind.RBrace or nk == TokenKind.RParen or nk == TokenKind.Comma or nk == TokenKind.Eof;
            const val: ExprId = if (!is_term) parseExpr(p)? else NO_NODE;
            const lbid = p.pool.pushLabeledBreak(LabeledBreakExpr{ span: span, label: label, value: val }) catch return ParseError.OutOfMemory;
            return p.pool.pushExpr(Expr{ LabeledBreak: lbid }) catch return ParseError.OutOfMemory;
        }
        const nk = p.peekKind();
        const is_term = nk == TokenKind.Semicolon or nk == TokenKind.RBrace or nk == TokenKind.RParen or nk == TokenKind.Comma or nk == TokenKind.Eof;
        const val: ExprId = if (!is_term) parseExpr(p)? else NO_NODE;
        return p.pool.pushExpr(Expr{ Break: SpanOptExpr{ span: span, value: val } }) catch return ParseError.OutOfMemory;
    }
    if (k == TokenKind.Return) {
        const nk = p.peekKind();
        const is_term = nk == TokenKind.Semicolon or nk == TokenKind.RBrace or nk == TokenKind.RParen or
            nk == TokenKind.Comma or nk == TokenKind.RBracket or nk == TokenKind.Else or nk == TokenKind.Eof;
        const val: ExprId = if (!is_term and !hasNewlineBetween(p, span.end, p.peekSpan().start)) parseExpr(p)? else NO_NODE;
        return p.pool.pushExpr(Expr{ Return: SpanOptExpr{ span: span, value: val } }) catch return ParseError.OutOfMemory;
    }
    if (k == TokenKind.If) {
        return parseIfExprPrimary(p, span);
    }
    if (k == TokenKind.While) {
        const wid = parseWhileAfterKw(p, span.start)?;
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
        return p.pool.pushExpr(Expr{ While: WhileExpr{ stmt: wid, else_expr: else_expr } }) catch return ParseError.OutOfMemory;
    }
    if (k == TokenKind.Slash) {
        return parseRegexLiteral(p, span);
    }
    const csym = contextualKwSym(k);
    if (csym.len > 0) {
        const sym = p.internSlice(csym)?;
        return p.pool.pushExpr(Expr{ Ident: Ident.new(span, sym) }) catch return ParseError.OutOfMemory;
    }
    p.emitUnexpected(k, span)?;
    return ParseError.SyntaxError;
}
