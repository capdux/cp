// cpc_cp/src/parser/expr.cp
// Expression parser: Pratt binary operator precedence, compound assignments,
// postfix chains (calls, generic calls, member/optional access, slicing/indexing,
// `?` propagation/fallback, `??`/`orelse`, `catch`, `as` cast, ranges, arrows).
// Source parity: cpc/src/parser/expr.rs (including catch (a as T) disambiguation).

import std from "std";
import { OwnedBytes, ManagedVec } from "cap:col";
import { Span, NO_NODE } from "../span.cp";
import { Token, TokenKind, isContextualIdent } from "../token.cp";
import {
    StrRef, IdRange, Ident,
    ExprId, TypeId, StmtId,
    Expr, Lit, BinaryOp, BinExpr, CallExpr, MemberExpr, SliceExpr,
    QuestionFallbackExpr, NullCoalesceExpr, CatchExpr, DowncastExpr,
    IndexExpr, ArrowExpr, ArrowBody, EnumInitExpr, EnumInitField,
    CastExpr, RangeExpr, TypeSpanExpr, ExprSpanExpr,
    LabeledContinueExpr, LabeledBreakExpr, LabeledBlockExpr, SpanOptExpr,
    ReturnStmt, Stmt, Pattern,
    TypeNode, ErrorType, ResultTypeNode
} from "../ast.cp";
import { Parser, ParseError } from "./state.cp";
import { parseType, parseGenericArgs, isGenericCallAhead } from "./types.cp";
import { parseBlock } from "./stmt.cp";
import { parsePrimary } from "./primary.cp";
import {
    isUpperTypeLike, trimSlice, sourceSlice, hasNewlineBetween,
    exprRightSpan, exprToMemberStr,
    isErrorTypeRhsStart, parseErrorTypeRhs
} from "./primary_util.cp";
import {
    parseEnumInitBraceFields, parseDelimitedExprList
} from "./primary_lit.cp";

// ============================================================================
// Public Entry Points
// ============================================================================

pub fn parseExpr(p: *Parser): ParseError!ExprId {
    const saved = p.enterExpr()?;
    const res = parseExprMinPrec(p, 0) catch (e) {
        p.leaveExpr(saved);
        return e;
    };
    p.leaveExpr(saved);
    return res;
}

pub fn parseAssignExpr(p: *Parser): ParseError!ExprId {
    return parseExpr(p);
}

// ============================================================================
// Helper Predicates & Builders
// ============================================================================

fn exprToTypeForErrUnion(p: *Parser, expr_id: ExprId): ParseError!TypeId {
    if (expr_id == NO_NODE) return NO_NODE;
    const node = p.pool.getExpr(expr_id);
    switch (node) {
        .TypeVal tv => { return tv.target_ty; },
        .Ident id => {
            return p.pool.pushType(TypeNode{ Ref: id }) catch return ParseError.OutOfMemory;
        },
        .Member mid => {
            const m = p.pool.getMemberExpr(mid);
            const base_ty = exprToTypeForErrUnion(p, m.obj)?;
            if (base_ty == NO_NODE) return NO_NODE;
            const bt = p.pool.getType(base_ty);
            switch (bt) {
                .Ref bid => {
                    let buf = OwnedBytes.init(p.alloc);
                    buf.appendSlice(p.pool.identText(p.source, bid)) catch return ParseError.OutOfMemory;
                    buf.appendByte('.') catch return ParseError.OutOfMemory;
                    buf.appendSlice(p.pool.identText(p.source, m.prop)) catch return ParseError.OutOfMemory;
                    const sym = p.internSlice(buf.asSlice())?;
                    return p.pool.pushType(TypeNode{
                        Ref: Ident.new(Span.new(bid.span.start, m.prop.span.end), sym),
                    }) catch return ParseError.OutOfMemory;
                },
                else => { return NO_NODE; },
            }
        },
        .Zig z => {
            return p.pool.pushType(TypeNode{ Ref: Ident.new(z.span, z.code) }) catch return ParseError.OutOfMemory;
        },
        .Call c => {
            const txt = trimSlice(sourceSlice(p, c.span.start, c.span.end));
            const sym = p.internSlice(txt)?;
            return p.pool.pushType(TypeNode{ Ref: Ident.new(c.span, sym) }) catch return ParseError.OutOfMemory;
        },
        else => { return NO_NODE; },
    }
}

fn isTypeLikeCallCallee(p: *Parser, callee_id: ExprId): bool {
    if (callee_id == NO_NODE) return false;
    const node = p.pool.getExpr(callee_id);
    switch (node) {
        .Ident id => { return isUpperTypeLike(p.pool.identText(p.source, id)); },
        .Member mid => {
            const m = p.pool.getMemberExpr(mid);
            return isUpperTypeLike(p.pool.identText(p.source, m.prop));
        },
        else => { return false; },
    }
}

fn looksLikeCallStructLitBrace(p: *Parser, callee_id: ExprId): bool {
    if (!p.check(TokenKind.LBrace)) return false;
    if (p.checkAt(1, TokenKind.Dot)) return true;
    if (!isTypeLikeCallCallee(p, callee_id)) return false;
    if (p.checkAt(1, TokenKind.RBrace)) return true;
    const snap = p.save();
    p.suppress_errors = true;
    * = p.bump() catch {
        p.restore(snap);
        return false;
    };
    const id_res = p.parseMemberIdent() catch null;
    const is_colon = id_res != null and p.check(TokenKind.Colon);
    p.restore(snap);
    return is_colon;
}

fn parseCallStructLit(p: *Parser, call_start: u32, end: u32): ParseError!ExprId {
    const full_sym = p.internSlice(trimSlice(sourceSlice(p, call_start, end)))?;
    * = p.bump()?;
    const fields = parseEnumInitBraceFields(p)?;
    const init_end = (p.expect(TokenKind.RBrace)?).end;
    const eid = p.pool.pushEnumInit(EnumInitExpr{
        span: Span.new(call_start, init_end),
        enum_name: Ident.new(Span.new(call_start, end), full_sym),
        variant_name: Ident.new(Span.new(end, end), StrRef.empty()),
        fields: fields,
        tuple_args: null,
    }) catch return ParseError.OutOfMemory;
    return p.pool.pushExpr(Expr{ EnumInit: eid }) catch return ParseError.OutOfMemory;
}

fn isPlausibleLowercaseGenericArg(p: *Parser, expr_id: ExprId): bool {
    const node = p.pool.getExpr(expr_id);
    switch (node) {
        .TypeVal tv => {
            const ty = p.pool.getType(tv.target_ty);
            switch (ty) {
                .Ref id => { return isUpperTypeLike(p.pool.identText(p.source, id)); },
                else => { return true; },
            }
        },
        else => { return true; },
    }
}

fn tryParseMemberGenericArgs(p: *Parser, left: ExprId, prop: Ident, is_prop_type_like: bool): ParseError!ExprId {
    if (!p.check(TokenKind.Less)) return NO_NODE;
    const snap = p.save();
    p.suppress_errors = true;
    const lt_tok = p.bump() catch {
        p.restore(snap);
        return NO_NODE;
    };
    const lt_start = lt_tok.span.start;
    let type_arg_exprs = ManagedVec<u32>.init(p.alloc);
    let gt_end: u32 = 0;
    let closed = false;
    while (!p.isAtEnd()) {
        if (p.check(TokenKind.Greater)) {
            const gt = p.bump() catch break;
            gt_end = gt.span.end;
            closed = true;
            break;
        }
        const arg_start = p.peekSpan().start;
        let arg_expr: ExprId = NO_NODE;
        if (p.check(TokenKind.IntLiteral)) {
            arg_expr = parsePrimary(p) catch NO_NODE;
        } else {
            const ty_res = parseType(p) catch NO_NODE;
            if (ty_res != NO_NODE) {
                arg_expr = p.pool.pushExpr(Expr{
                    TypeVal: TypeSpanExpr{
                        span: Span.new(arg_start, p.prev_token_end),
                        target_ty: ty_res,
                    },
                }) catch return ParseError.OutOfMemory;
            }
        }
        if (arg_expr == NO_NODE) {
            p.restore(snap);
            return NO_NODE;
        }
        type_arg_exprs.push(arg_expr) catch return ParseError.OutOfMemory;
        if (p.check(TokenKind.Comma)) {
            * = p.bump() catch {};
        } else if (p.check(TokenKind.Greater)) {
            const gt = p.bump() catch break;
            gt_end = gt.span.end;
            closed = true;
            break;
        } else {
            p.restore(snap);
            return NO_NODE;
        }
    }
    if (!closed or type_arg_exprs.len == 0) {
        p.restore(snap);
        return NO_NODE;
    }
    p.suppress_errors = snap.suppress_errors;
    const nk = p.peekKind();
    const member_start = p.pool.exprSpan(left).start;
    if (nk == TokenKind.Dot and is_prop_type_like) {
        const mid = p.pool.pushMemberExpr(MemberExpr{
            span: Span.new(member_start, prop.span.end),
            obj: left,
            prop: prop,
        }) catch return ParseError.OutOfMemory;
        const callee = p.pool.pushExpr(Expr{ Member: mid }) catch return ParseError.OutOfMemory;
        const args = p.pool.pushIdList(type_arg_exprs.asSlice()) catch return ParseError.OutOfMemory;
        return p.pool.pushExpr(Expr{
            Call: CallExpr{ span: Span.new(member_start, gt_end), callee: callee, args: args, is_comptime: false },
        }) catch return ParseError.OutOfMemory;
    }
    if (nk == TokenKind.LParen) {
        let all_plausible = is_prop_type_like;
        if (!all_plausible) {
            all_plausible = true;
            let i: usize = 0;
            while (i < type_arg_exprs.len) : (i += 1) {
                if (!isPlausibleLowercaseGenericArg(p, type_arg_exprs.items[i])) {
                    all_plausible = false;
                    break;
                }
            }
        }
        if (all_plausible) {
            * = p.bump()?;
            while (!p.check(TokenKind.RParen) and !p.isAtEnd()) {
                const a = parseExpr(p)?;
                type_arg_exprs.push(a) catch return ParseError.OutOfMemory;
                if (p.check(TokenKind.Comma)) * = p.bump()?;
            }
            const end = (p.expect(TokenKind.RParen)?).end;
            const mid = p.pool.pushMemberExpr(MemberExpr{
                span: Span.new(member_start, prop.span.end),
                obj: left,
                prop: prop,
            }) catch return ParseError.OutOfMemory;
            const callee = p.pool.pushExpr(Expr{ Member: mid }) catch return ParseError.OutOfMemory;
            const args = p.pool.pushIdList(type_arg_exprs.asSlice()) catch return ParseError.OutOfMemory;
            return p.pool.pushExpr(Expr{
                Call: CallExpr{ span: Span.new(member_start, end), callee: callee, args: args, is_comptime: false },
            }) catch return ParseError.OutOfMemory;
        }
    }
    if (nk == TokenKind.LBrace and is_prop_type_like) {
        * = p.bump()?;
        const fields = parseEnumInitBraceFields(p)?;
        const end = (p.expect(TokenKind.RBrace)?).end;
        let name_buf = OwnedBytes.init(p.alloc);
        const ok = exprToMemberStr(p, left, &name_buf)?;
        if (!ok) {
            name_buf.appendSlice("Unknown") catch return ParseError.OutOfMemory;
        }
        name_buf.appendByte('.') catch return ParseError.OutOfMemory;
        name_buf.appendSlice(p.pool.identText(p.source, prop)) catch return ParseError.OutOfMemory;
        name_buf.appendSlice(sourceSlice(p, lt_start, gt_end)) catch return ParseError.OutOfMemory;
        const full_sym = p.internSlice(name_buf.asSlice())?;
        const eid = p.pool.pushEnumInit(EnumInitExpr{
            span: Span.new(member_start, end),
            enum_name: Ident.new(Span.new(member_start, gt_end), full_sym),
            variant_name: Ident.new(prop.span, StrRef.empty()),
            fields: fields,
            tuple_args: null,
        }) catch return ParseError.OutOfMemory;
        return p.pool.pushExpr(Expr{ EnumInit: eid }) catch return ParseError.OutOfMemory;
    }
    p.restore(snap);
    return NO_NODE;
}

// ============================================================================
// Shared Postfix Helpers (`.`, `[...]`, `orelse`, `??`, `catch`)
// ============================================================================

fn parseDotPostfix(p: *Parser, left: ExprId): ParseError!ExprId {
    if (p.checkAt(1, TokenKind.Star)) {
        * = p.bump()?;
        * = p.bump()?;
        return p.pool.pushExpr(Expr{ Deref: left }) catch return ParseError.OutOfMemory;
    }
    if (p.checkAt(1, TokenKind.Question)) {
        * = p.bump()?;
        * = p.bump()?;
        return p.pool.pushExpr(Expr{ Unwrap: left }) catch return ParseError.OutOfMemory;
    }
    if (p.checkAt(1, TokenKind.QuestionDot)) {
        * = p.bump()?;
        * = p.bump()?;
        const unwrapped = p.pool.pushExpr(Expr{ Unwrap: left }) catch return ParseError.OutOfMemory;
        const prop = p.parseMemberIdent()?;
        const mid = p.pool.pushMemberExpr(MemberExpr{
            span: Span.new(p.pool.exprSpan(unwrapped).start, prop.span.end),
            obj: unwrapped,
            prop: prop,
        }) catch return ParseError.OutOfMemory;
        return p.pool.pushExpr(Expr{ Member: mid }) catch return ParseError.OutOfMemory;
    }
    if (p.checkAt(1, TokenKind.Tilde)) {
        * = p.bump()?;
        const tilde_span = (p.bump()?).span;
        const dtor = p.parseMemberIdent()?;
        const dtxt = p.pool.identText(p.source, dtor);
        let dtor_sym: []const u8 = "";
        if (std.mem.eql(u8, dtxt, "init")) {
            dtor_sym = "__cp_deinit";
        } else if (std.mem.eql(u8, dtxt, "errinit")) {
            dtor_sym = "__cp_errdeinit";
        } else {
            p.emitGeneric("expected '~init' or '~errinit' after '.~'", dtor.span)?;
            return ParseError.SyntaxError;
        }
        const sym = p.internSlice(dtor_sym)?;
        const mid = p.pool.pushMemberExpr(MemberExpr{
            span: Span.new(p.pool.exprSpan(left).start, dtor.span.end),
            obj: left,
            prop: Ident.new(Span.new(tilde_span.start, dtor.span.end), sym),
        }) catch return ParseError.OutOfMemory;
        return p.pool.pushExpr(Expr{ Member: mid }) catch return ParseError.OutOfMemory;
    }
    * = p.bump()?;
    const prop = p.parseMemberIdent()?;
    const ptxt = p.pool.identText(p.source, prop);
    const lnode = p.pool.getExpr(left);
    switch (lnode) {
        .Ident obj_id => {
            const otxt = p.pool.identText(p.source, obj_id);
            if (std.mem.eql(u8, otxt, "Box") and std.mem.eql(u8, ptxt, "new") and p.check(TokenKind.LParen)) {
                * = p.bump()?;
                const inner = parseExpr(p)?;
                * = p.expect(TokenKind.RParen)?;
                return p.pool.pushExpr(Expr{ BoxNew: inner }) catch return ParseError.OutOfMemory;
            }
            if (std.mem.eql(u8, otxt, "JSON") and (std.mem.eql(u8, ptxt, "parse") or std.mem.eql(u8, ptxt, "decode")) and p.check(TokenKind.Less)) {
                const l_span = (p.bump()?).span;
                const target_ty = parseType(p)?;
                const r_span = p.expect(TokenKind.Greater)?;
                * = p.expect(TokenKind.LParen)?;
                let args = ManagedVec<u32>.init(p.alloc);
                const tv = p.pool.pushExpr(Expr{
                    TypeVal: TypeSpanExpr{ span: Span.new(l_span.start, r_span.end), target_ty: target_ty },
                }) catch return ParseError.OutOfMemory;
                args.push(tv) catch return ParseError.OutOfMemory;
                while (!p.check(TokenKind.RParen) and !p.isAtEnd()) {
                    const a = parseExpr(p)?;
                    args.push(a) catch return ParseError.OutOfMemory;
                    if (p.check(TokenKind.Comma)) * = p.bump()?;
                }
                const end = (p.expect(TokenKind.RParen)?).end;
                const mid = p.pool.pushMemberExpr(MemberExpr{
                    span: Span.new(obj_id.span.start, prop.span.end),
                    obj: left,
                    prop: prop,
                }) catch return ParseError.OutOfMemory;
                const callee = p.pool.pushExpr(Expr{ Member: mid }) catch return ParseError.OutOfMemory;
                const arange = p.pool.pushIdList(args.asSlice()) catch return ParseError.OutOfMemory;
                return p.pool.pushExpr(Expr{
                    Call: CallExpr{ span: Span.new(obj_id.span.start, end), callee: callee, args: arange, is_comptime: false },
                }) catch return ParseError.OutOfMemory;
            }
            if (std.mem.eql(u8, otxt, "reflect")) {
                if (std.mem.eql(u8, ptxt, "type") and p.check(TokenKind.Less)) {
                    * = p.bump()?;
                    const target_ty = parseType(p)?;
                    * = p.expect(TokenKind.Greater)?;
                    * = p.expect(TokenKind.LParen)?;
                    const end_tok = p.expect(TokenKind.RParen)?;
                    return p.pool.pushExpr(Expr{
                        ReflectType: TypeSpanExpr{ span: Span.new(obj_id.span.start, end_tok.end), target_ty: target_ty },
                    }) catch return ParseError.OutOfMemory;
                }
                if (std.mem.eql(u8, ptxt, "of") and p.check(TokenKind.LParen)) {
                    * = p.bump()?;
                    const inner = parseExpr(p)?;
                    const end_tok = p.expect(TokenKind.RParen)?;
                    return p.pool.pushExpr(Expr{
                        ReflectOf: ExprSpanExpr{ span: Span.new(obj_id.span.start, end_tok.end), expr: inner },
                    }) catch return ParseError.OutOfMemory;
                }
            }
        },
        else => {},
    }
    if ((std.mem.eql(u8, ptxt, "downcast") or std.mem.eql(u8, ptxt, "downcast_mut")) and p.check(TokenKind.Less)) {
        * = p.bump()?;
        const target_ty = p.parseIdent()?;
        * = p.expect(TokenKind.Greater)?;
        * = p.expect(TokenKind.LParen)?;
        * = p.expect(TokenKind.RParen)?;
        const did = p.pool.pushDowncastExpr(DowncastExpr{
            obj: left,
            target_ty: target_ty,
            is_mut: std.mem.eql(u8, ptxt, "downcast_mut"),
        }) catch return ParseError.OutOfMemory;
        return p.pool.pushExpr(Expr{ Downcast: did }) catch return ParseError.OutOfMemory;
    }
    const is_prop_type_like = isUpperTypeLike(ptxt);
    if (p.check(TokenKind.Less)) {
        const generic_expr = tryParseMemberGenericArgs(p, left, prop, is_prop_type_like)?;
        if (generic_expr != NO_NODE) return generic_expr;
    }
    let is_enum_variant_init = false;
    let left_ident = Ident.empty();
    switch (lnode) {
        .Ident obj_id => {
            left_ident = obj_id;
            is_enum_variant_init = isUpperTypeLike(p.pool.identText(p.source, obj_id)) and is_prop_type_like;
        },
        else => {},
    }
    if ((is_enum_variant_init or is_prop_type_like) and p.check(TokenKind.LBrace)) {
        * = p.bump()?;
        const fields = parseEnumInitBraceFields(p)?;
        const end = (p.expect(TokenKind.RBrace)?).end;
        let enum_name = left_ident;
        let variant_name = prop;
        if (!is_enum_variant_init) {
            let name_buf = OwnedBytes.init(p.alloc);
            const ok = exprToMemberStr(p, left, &name_buf)?;
            if (!ok) name_buf.appendSlice("Unknown") catch return ParseError.OutOfMemory;
            name_buf.appendByte('.') catch return ParseError.OutOfMemory;
            name_buf.appendSlice(ptxt) catch return ParseError.OutOfMemory;
            const full_sym = p.internSlice(name_buf.asSlice())?;
            enum_name = Ident.new(Span.new(p.pool.exprSpan(left).start, prop.span.end), full_sym);
            variant_name = Ident.new(prop.span, StrRef.empty());
        }
        const eid = p.pool.pushEnumInit(EnumInitExpr{
            span: Span.new(p.pool.exprSpan(left).start, end),
            enum_name: enum_name,
            variant_name: variant_name,
            fields: fields,
            tuple_args: null,
        }) catch return ParseError.OutOfMemory;
        return p.pool.pushExpr(Expr{ EnumInit: eid }) catch return ParseError.OutOfMemory;
    }
    if (is_enum_variant_init and p.check(TokenKind.LBracket)) {
        * = p.bump()?;
        const t_args = parseDelimitedExprList(p, TokenKind.RBracket)?;
        const end = (p.expect(TokenKind.RBracket)?).end;
        const eid = p.pool.pushEnumInit(EnumInitExpr{
            span: Span.new(p.pool.exprSpan(left).start, end),
            enum_name: left_ident,
            variant_name: prop,
            fields: null,
            tuple_args: t_args,
        }) catch return ParseError.OutOfMemory;
        return p.pool.pushExpr(Expr{ EnumInit: eid }) catch return ParseError.OutOfMemory;
    }
    if (is_enum_variant_init and p.check(TokenKind.LParen)) {
        * = p.bump()?;
        const t_args = parseDelimitedExprList(p, TokenKind.RParen)?;
        const end = (p.expect(TokenKind.RParen)?).end;
        const eid = p.pool.pushEnumInit(EnumInitExpr{
            span: Span.new(p.pool.exprSpan(left).start, end),
            enum_name: left_ident,
            variant_name: prop,
            fields: null,
            tuple_args: t_args,
        }) catch return ParseError.OutOfMemory;
        return p.pool.pushExpr(Expr{ EnumInit: eid }) catch return ParseError.OutOfMemory;
    }
    const mid = p.pool.pushMemberExpr(MemberExpr{
        span: Span.new(p.pool.exprSpan(left).start, prop.span.end),
        obj: left,
        prop: prop,
    }) catch return ParseError.OutOfMemory;
    return p.pool.pushExpr(Expr{ Member: mid }) catch return ParseError.OutOfMemory;
}

fn parseBracketPostfix(p: *Parser, left: ExprId): ParseError!ExprId {
    * = p.bump()?;
    let start_idx: ExprId = NO_NODE;
    let end_idx: ExprId = NO_NODE;
    let sentinel: ExprId = NO_NODE;
    let is_slice = false;
    if (p.check(TokenKind.DotDot)) {
        * = p.bump()?;
        is_slice = true;
        if (!p.check(TokenKind.RBracket) and !p.check(TokenKind.Colon)) {
            end_idx = parseExpr(p)?;
        }
    } else {
        const idx = parseExpr(p)?;
        const idx_node = p.pool.getExpr(idx);
        let unpacked_range = false;
        switch (idx_node) {
            .Range r => {
                if (!r.inclusive) {
                    is_slice = true;
                    start_idx = r.start;
                    end_idx = r.end;
                    unpacked_range = true;
                }
            },
            else => {},
        }
        if (!unpacked_range) {
            if (p.check(TokenKind.DotDot)) {
                * = p.bump()?;
                is_slice = true;
                start_idx = idx;
                if (!p.check(TokenKind.RBracket) and !p.check(TokenKind.Colon)) {
                    end_idx = parseExpr(p)?;
                }
            } else {
                start_idx = idx;
            }
        }
    }
    if (is_slice and p.check(TokenKind.Colon)) {
        * = p.bump()?;
        sentinel = parseExpr(p)?;
    }
    const end_span = p.expect(TokenKind.RBracket)?;
    if (is_slice) {
        return p.pool.pushExpr(Expr{
            Slice: SliceExpr{
                span: Span.new(p.pool.exprSpan(left).start, end_span.end),
                obj: left,
                start: start_idx,
                end: end_idx,
                sentinel: sentinel,
            },
        }) catch return ParseError.OutOfMemory;
    }
    return p.pool.pushExpr(Expr{
        Index: IndexExpr{ obj: left, index: start_idx },
    }) catch return ParseError.OutOfMemory;
}

fn parseOptDotPostfix(p: *Parser, left: ExprId): ParseError!ExprId {
    * = p.bump()?;
    const prop = p.parseMemberIdent()?;
    const omid = p.pool.pushMemberExpr(MemberExpr{
        span: Span.new(p.pool.exprSpan(left).start, prop.span.end),
        obj: left,
        prop: prop,
    }) catch return ParseError.OutOfMemory;
    const opt_mem = p.pool.pushExpr(Expr{ OptMember: omid }) catch return ParseError.OutOfMemory;
    if (p.check(TokenKind.LParen)) {
        * = p.bump()?;
        const args = parseDelimitedExprList(p, TokenKind.RParen)?;
        const end = (p.expect(TokenKind.RParen)?).end;
        return p.pool.pushExpr(Expr{
            OptCall: CallExpr{
                span: Span.new(p.pool.exprSpan(opt_mem).start, end),
                callee: opt_mem,
                args: args,
                is_comptime: false,
            },
        }) catch return ParseError.OutOfMemory;
    }
    return opt_mem;
}

fn parseBreakRhs(p: *Parser, span: Span): ParseError!ExprId {
    if (p.check(TokenKind.Colon)) {
        * = p.bump()?;
        const label = p.parseIdent()?;
        const nk = p.peekKind();
        const is_term = nk == TokenKind.Semicolon or nk == TokenKind.RBrace or nk == TokenKind.RParen or
            nk == TokenKind.Comma or nk == TokenKind.RBracket or nk == TokenKind.Eof;
        const val: ExprId = if (!is_term and !hasNewlineBetween(p, label.span.end, p.peekSpan().start)) parseExpr(p)? else NO_NODE;
        const lbid = p.pool.pushLabeledBreak(LabeledBreakExpr{ span: span, label: label, value: val }) catch return ParseError.OutOfMemory;
        return p.pool.pushExpr(Expr{ LabeledBreak: lbid }) catch return ParseError.OutOfMemory;
    }
    const nk = p.peekKind();
    const is_term = nk == TokenKind.Semicolon or nk == TokenKind.RBrace or nk == TokenKind.RParen or
        nk == TokenKind.Comma or nk == TokenKind.RBracket or nk == TokenKind.Eof;
    const val: ExprId = if (!is_term and !hasNewlineBetween(p, span.end, p.peekSpan().start)) parseExpr(p)? else NO_NODE;
    return p.pool.pushExpr(Expr{ Break: SpanOptExpr{ span: span, value: val } }) catch return ParseError.OutOfMemory;
}

fn parseReturnRhs(p: *Parser, span: Span): ParseError!ExprId {
    const nk = p.peekKind();
    const is_term = nk == TokenKind.Semicolon or nk == TokenKind.RBrace or nk == TokenKind.RParen or nk == TokenKind.Eof;
    const val: ExprId = if (!is_term and !hasNewlineBetween(p, span.end, p.peekSpan().start)) parseExpr(p)? else NO_NODE;
    return p.pool.pushExpr(Expr{ Return: SpanOptExpr{ span: span, value: val } }) catch return ParseError.OutOfMemory;
}

fn parseOrelseRhs(p: *Parser, is_qq: bool): ParseError!ExprId {
    if (p.check(TokenKind.Continue)) {
        const span = (p.bump()?).span;
        if (p.check(TokenKind.Colon)) {
            * = p.bump()?;
            const label = p.parseIdent()?;
            const lcid = p.pool.pushLabeledContinue(LabeledContinueExpr{ span: span, label: label }) catch return ParseError.OutOfMemory;
            return p.pool.pushExpr(Expr{ LabeledContinue: lcid }) catch return ParseError.OutOfMemory;
        }
        return p.pool.pushExpr(Expr{ Continue: span }) catch return ParseError.OutOfMemory;
    }
    if (p.check(TokenKind.Break)) {
        const span = (p.bump()?).span;
        return parseBreakRhs(p, span);
    }
    if (p.check(TokenKind.Return)) {
        const span = (p.bump()?).span;
        return parseReturnRhs(p, span);
    }
    if (p.check(TokenKind.LBrace)) {
        let is_stmt_block = !is_qq;
        if (is_qq) {
            const nk = p.peekKindAt(1);
            is_stmt_block = match (nk) {
                TokenKind.Return, TokenKind.Break, TokenKind.Continue, TokenKind.Let,
                TokenKind.Const, TokenKind.If, TokenKind.While, TokenKind.For,
                TokenKind.Switch, TokenKind.Match, TokenKind.Defer, TokenKind.ErrDefer,
                TokenKind.Unsafe => true,
                else => false,
            };
        }
        if (is_stmt_block) {
            const blk = parseBlock(p)?;
            const lbid = p.pool.pushLabeledBlock(LabeledBlockExpr{ label: null, block: blk }) catch return ParseError.OutOfMemory;
            return p.pool.pushExpr(Expr{ LabeledBlock: lbid }) catch return ParseError.OutOfMemory;
        }
    }
    return parseExpr(p);
}

fn isValidCatchAfterParen(k: TokenKind): bool {
    return match (k) {
        TokenKind.LBrace, TokenKind.Return, TokenKind.Break, TokenKind.Continue,
        TokenKind.If, TokenKind.Switch, TokenKind.Match, TokenKind.While,
        TokenKind.For, TokenKind.Unsafe, TokenKind.Try, TokenKind.Await,
        TokenKind.New, TokenKind.Move, TokenKind.Own, TokenKind.Ident,
        TokenKind.IntLiteral, TokenKind.FloatLiteral, TokenKind.StringLiteral,
        TokenKind.TemplateStringRaw, TokenKind.Null, TokenKind.Undefined,
        TokenKind.Bang, TokenKind.Tilde, TokenKind.LParen, TokenKind.At,
        TokenKind.HashLBrace, TokenKind.ZigEscape, TokenKind.ErrorKw,
        TokenKind.U8, TokenKind.I8, TokenKind.U16, TokenKind.I16,
        TokenKind.U32, TokenKind.I32, TokenKind.U64, TokenKind.I64,
        TokenKind.U128, TokenKind.I128, TokenKind.F32, TokenKind.F64,
        TokenKind.ISize, TokenKind.USize, TokenKind.Bool, TokenKind.String,
        TokenKind.CStr => true,
        else => false,
    };
}

fn parseCatchPostfix(p: *Parser, left: ExprId): ParseError!ExprId {
    * = p.bump()?;
    let is_err_mut = false;
    let err_ident: Ident? = null;
    if (p.check(TokenKind.LParen)) {
        const snap = p.save();
        p.suppress_errors = true;
        let is_capture = false;
        * = p.bump() catch {};
        if (p.check(TokenKind.Mut)) {
            * = p.bump() catch {};
            is_err_mut = true;
        }
        const pk = p.peekKind();
        let is_literal_kw = pk == TokenKind.Null or pk == TokenKind.Undefined;
        if (!is_literal_kw and pk == TokenKind.Ident) {
            const t = p.tokenText(p.peek());
            if (std.mem.eql(u8, t, "true") or std.mem.eql(u8, t, "false")) {
                is_literal_kw = true;
            }
        }
        if (!is_literal_kw) {
            const id_opt: Ident? = p.parseIdent() catch null;
            if (id := id_opt) {
                if (p.check(TokenKind.RParen)) {
                    * = p.bump() catch {};
                    if (is_err_mut or isValidCatchAfterParen(p.peekKind())) {
                        err_ident = id;
                        is_capture = true;
                    }
                }
            }
        }
        if (is_capture) {
            p.suppress_errors = snap.suppress_errors;
        } else {
            p.restore(snap);
            is_err_mut = false;
        }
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
            * = p.bump() catch {};
            is_err_mut = true;
            is_binding = true;
        }
        if (p.check(TokenKind.Ident) or p.check(TokenKind.ErrorKw) or p.check(TokenKind.Auto)) {
            const id_opt: Ident? = p.parseIdent() catch null;
            if (id := id_opt) {
                if (p.check(TokenKind.FatArrow)) {
                    * = p.bump() catch {};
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
    const cid = p.pool.pushCatchExpr(CatchExpr{
        expr: left,
        err_ident: err_ident,
        is_err_mut: is_err_mut,
        body: body,
    }) catch return ParseError.OutOfMemory;
    return p.pool.pushExpr(Expr{ Catch: cid }) catch return ParseError.OutOfMemory;
}

fn isQuestionFallbackStart(k: TokenKind): bool {
    return match (k) {
        TokenKind.IntLiteral, TokenKind.FloatLiteral, TokenKind.StringLiteral,
        TokenKind.TemplateStringRaw, TokenKind.Ident, TokenKind.Null,
        TokenKind.New, TokenKind.LParen, TokenKind.LBracket, TokenKind.Minus => true,
        else => false,
    };
}

fn tryParseDirectGenericCall(p: *Parser, left: ExprId): ParseError!ExprId {
    if (!p.check(TokenKind.Less)) return NO_NODE;
    const lnode = p.pool.getExpr(left);
    let is_ident = false;
    switch (lnode) {
        .Ident => { is_ident = true; },
        else => {},
    }
    if (!is_ident) return NO_NODE;
    if (!isGenericCallAhead(p)) return NO_NODE;
    const snap = p.save();
    const type_arg_range = parseGenericArgs(p) catch {
        p.restore(snap);
        return NO_NODE;
    };
    if (!p.check(TokenKind.LParen)) {
        p.restore(snap);
        return NO_NODE;
    }
    * = p.bump()?;
    let args = ManagedVec<u32>.init(p.alloc);
    const tids = p.pool.getIdSlice(type_arg_range);
    let i: usize = 0;
    while (i < tids.len) : (i += 1) {
        const tv = p.pool.pushExpr(Expr{
            TypeVal: TypeSpanExpr{ span: p.pool.exprSpan(left), target_ty: tids[i] },
        }) catch return ParseError.OutOfMemory;
        args.push(tv) catch return ParseError.OutOfMemory;
    }
    while (!p.check(TokenKind.RParen) and !p.isAtEnd()) {
        const a = parseExpr(p)?;
        args.push(a) catch return ParseError.OutOfMemory;
        if (p.check(TokenKind.Comma)) * = p.bump()?;
    }
    const call_start = p.pool.exprSpan(left).start;
    const end = (p.expect(TokenKind.RParen)?).end;
    const arange = p.pool.pushIdList(args.asSlice()) catch return ParseError.OutOfMemory;
    return p.pool.pushExpr(Expr{
        Call: CallExpr{ span: Span.new(call_start, end), callee: left, args: arange, is_comptime: false },
    }) catch return ParseError.OutOfMemory;
}

// ============================================================================
// Binary Operator Table & Precedence
// ============================================================================

fn peekCompoundAssignOp(k: TokenKind): BinaryOp? {
    return match (k) {
        TokenKind.PlusAssign => BinaryOp.Add,
        TokenKind.MinusAssign => BinaryOp.Sub,
        TokenKind.StarAssign => BinaryOp.Mul,
        TokenKind.SlashAssign => BinaryOp.Div,
        TokenKind.PercentAssign => BinaryOp.Mod,
        TokenKind.AmpAssign => BinaryOp.BitAnd,
        TokenKind.PipeAssign => BinaryOp.BitOr,
        TokenKind.CaretAssign => BinaryOp.BitXor,
        TokenKind.ShlAssign => BinaryOp.Shl,
        TokenKind.ShrAssign => BinaryOp.Shr,
        TokenKind.WrappingAddAssign => BinaryOp.WrappingAdd,
        TokenKind.WrappingSubAssign => BinaryOp.WrappingSub,
        TokenKind.WrappingMulAssign => BinaryOp.WrappingMul,
        TokenKind.SaturatingAddAssign => BinaryOp.SaturatingAdd,
        TokenKind.SaturatingSubAssign => BinaryOp.SaturatingSub,
        TokenKind.SaturatingMulAssign => BinaryOp.SaturatingMul,
        TokenKind.SaturatingShlAssign => BinaryOp.SaturatingShl,
        else => null,
    };
}

fn peekBinaryOp(p: *Parser): BinaryOp? {
    const k = p.peekKind();
    return match (k) {
        TokenKind.Plus => BinaryOp.Add,
        TokenKind.PlusPlus => BinaryOp.Concat,
        TokenKind.Minus => BinaryOp.Sub,
        TokenKind.Star => {
            if (p.checkAt(1, TokenKind.Star)) return BinaryOp.Repeat;
            if (p.checkAt(1, TokenKind.Assign)) return null;
            return BinaryOp.Mul;
        },
        TokenKind.WrappingAdd => BinaryOp.WrappingAdd,
        TokenKind.WrappingSub => BinaryOp.WrappingSub,
        TokenKind.WrappingMul => BinaryOp.WrappingMul,
        TokenKind.SaturatingAdd => BinaryOp.SaturatingAdd,
        TokenKind.SaturatingSub => BinaryOp.SaturatingSub,
        TokenKind.SaturatingMul => BinaryOp.SaturatingMul,
        TokenKind.SaturatingShl => BinaryOp.SaturatingShl,
        TokenKind.Slash => BinaryOp.Div,
        TokenKind.Percent => BinaryOp.Mod,
        TokenKind.Ampersand => BinaryOp.BitAnd,
        TokenKind.Pipe => BinaryOp.BitOr,
        TokenKind.Caret => BinaryOp.BitXor,
        TokenKind.Shl => BinaryOp.Shl,
        TokenKind.Shr => BinaryOp.Shr,
        TokenKind.AmpAmp => BinaryOp.LogicalAnd,
        TokenKind.PipePipe => BinaryOp.LogicalOr,
        TokenKind.Ident => {
            const t = p.tokenText(p.peek());
            if (std.mem.eql(u8, t, "and")) return BinaryOp.LogicalAnd;
            if (std.mem.eql(u8, t, "or")) return BinaryOp.LogicalOr;
            return null;
        },
        TokenKind.Assign => BinaryOp.Assign,
        TokenKind.Eq => BinaryOp.Eq,
        TokenKind.NotEq => BinaryOp.NotEq,
        TokenKind.Less => BinaryOp.Lt,
        TokenKind.LessEq => BinaryOp.LtEq,
        TokenKind.Greater => BinaryOp.Gt,
        TokenKind.GreaterEq => BinaryOp.GtEq,
        TokenKind.Pipeline => BinaryOp.Pipe,
        else => null,
    };
}

fn opPrecedence(op: BinaryOp): u8 {
    return match (op) {
        BinaryOp.Assign => 1,
        BinaryOp.LogicalOr => 2,
        BinaryOp.LogicalAnd => 3,
        BinaryOp.BitOr => 4,
        BinaryOp.BitXor => 5,
        BinaryOp.BitAnd => 6,
        BinaryOp.Eq, BinaryOp.NotEq => 7,
        BinaryOp.Lt, BinaryOp.LtEq, BinaryOp.Gt, BinaryOp.GtEq => 8,
        BinaryOp.Pipe => 9,
        BinaryOp.Shl, BinaryOp.Shr, BinaryOp.SaturatingShl => 10,
        BinaryOp.Add, BinaryOp.Concat, BinaryOp.Sub,
        BinaryOp.WrappingAdd, BinaryOp.WrappingSub,
        BinaryOp.SaturatingAdd, BinaryOp.SaturatingSub => 11,
        BinaryOp.Mul, BinaryOp.Div, BinaryOp.Mod,
        BinaryOp.WrappingMul, BinaryOp.SaturatingMul,
        BinaryOp.Repeat => 12,
    };
}

// ============================================================================
// Pratt Expression Parser (`parseExprMinPrec`)
// ============================================================================

pub fn parseExprMinPrec(p: *Parser, min_prec: u8): ParseError!ExprId {
    let left = parsePrimary(p)?;
    // Postfix loop
    while (!p.isAtEnd()) {
        const k = p.peekKind();
        if (k == TokenKind.Less) {
            const gcall = tryParseDirectGenericCall(p, left)?;
            if (gcall != NO_NODE) {
                left = gcall;
                continue;
            }
            break;
        }
        if (k == TokenKind.LParen or k == TokenKind.Bang) {
            let is_comptime = false;
            if (k == TokenKind.Bang) {
                if (p.checkAt(1, TokenKind.LParen)) {
                    * = p.bump()?;
                    is_comptime = true;
                } else {
                    const next_start = p.peekSpan().start;
                    const same_line = !hasNewlineBetween(p, p.prev_token_end, next_start);
                    if (same_line) {
                        const ok_ty = exprToTypeForErrUnion(p, left)?;
                        if (ok_ty != NO_NODE) {
                            const nk = p.peekKindAt(1);
                            if (nk == TokenKind.Ident or nk == TokenKind.ErrorKw or nk == TokenKind.LParen or nk == TokenKind.LBrace) {
                                const snap = p.save();
                                * = p.bump()?;
                                let is_anyerror = false;
                                const otnode = p.pool.getType(ok_ty);
                                switch (otnode) {
                                    .Ref id => {
                                        const itxt = p.pool.identText(p.source, id);
                                        if (std.mem.eql(u8, itxt, "anyerror") or std.mem.eql(u8, itxt, "AnyErr")) {
                                            is_anyerror = true;
                                        }
                                    },
                                    else => {},
                                }
                                if (is_anyerror) {
                                    const inner = parseType(p)?;
                                    const rty = p.pool.pushType(TypeNode{
                                        ResultType: ResultTypeNode{ ok_ty: inner, err_ty: ErrorType.AnyErr },
                                    }) catch return ParseError.OutOfMemory;
                                    left = p.pool.pushExpr(Expr{
                                        TypeVal: TypeSpanExpr{
                                            span: Span.new(p.pool.exprSpan(left).start, p.prev_token_end),
                                            target_ty: rty,
                                        },
                                    }) catch return ParseError.OutOfMemory;
                                    continue;
                                }
                                if (isErrorTypeRhsStart(p)) {
                                    const err_ty = parseErrorTypeRhs(p)?;
                                    const rty = p.pool.pushType(TypeNode{
                                        ResultType: ResultTypeNode{ ok_ty: ok_ty, err_ty: err_ty },
                                    }) catch return ParseError.OutOfMemory;
                                    left = p.pool.pushExpr(Expr{
                                        TypeVal: TypeSpanExpr{
                                            span: Span.new(p.pool.exprSpan(left).start, p.prev_token_end),
                                            target_ty: rty,
                                        },
                                    }) catch return ParseError.OutOfMemory;
                                    continue;
                                }
                                p.restore(snap);
                            } else if (nk == TokenKind.Semicolon or nk == TokenKind.RParen or nk == TokenKind.Comma or nk == TokenKind.RBrace) {
                                const bang_span = (p.bump()?).span;
                                const euty = p.pool.pushType(TypeNode{ ErrorUnion: ok_ty }) catch return ParseError.OutOfMemory;
                                left = p.pool.pushExpr(Expr{
                                    TypeVal: TypeSpanExpr{
                                        span: Span.new(p.pool.exprSpan(left).start, bang_span.end),
                                        target_ty: euty,
                                    },
                                }) catch return ParseError.OutOfMemory;
                                continue;
                            }
                        }
                    }
                    break;
                }
            }
            * = p.expect(TokenKind.LParen)?;
            const args = parseDelimitedExprList(p, TokenKind.RParen)?;
            const call_start = p.pool.exprSpan(left).start;
            const end = (p.expect(TokenKind.RParen)?).end;
            const prev_callee = left;
            left = p.pool.pushExpr(Expr{
                Call: CallExpr{
                    span: Span.new(call_start, end),
                    callee: prev_callee,
                    args: args,
                    is_comptime: is_comptime,
                },
            }) catch return ParseError.OutOfMemory;
            if (looksLikeCallStructLitBrace(p, prev_callee)) {
                left = parseCallStructLit(p, call_start, end)?;
            }
            continue;
        }
        if (k == TokenKind.QuestionDot) {
            left = parseOptDotPostfix(p, left)?;
            continue;
        }
        if (k == TokenKind.DotQuestion) {
            * = p.bump()?;
            left = p.pool.pushExpr(Expr{ Unwrap: left }) catch return ParseError.OutOfMemory;
            continue;
        }
        if (k == TokenKind.Dot) {
            left = parseDotPostfix(p, left)?;
            continue;
        }
        if (k == TokenKind.Question) {
            const q_span = (p.bump()?).span;
            const lnode = p.pool.getExpr(left);
            switch (lnode) {
                .TypeVal tv => {
                    const opt_ty = p.pool.pushType(TypeNode{ Optional: tv.target_ty }) catch return ParseError.OutOfMemory;
                    left = p.pool.pushExpr(Expr{
                        TypeVal: TypeSpanExpr{ span: Span.new(tv.span.start, q_span.end), target_ty: opt_ty },
                    }) catch return ParseError.OutOfMemory;
                    continue;
                },
                else => {},
            }
            if (p.check(TokenKind.Continue)) {
                const sp = (p.bump()?).span;
                const fb = p.pool.pushExpr(Expr{ Continue: sp }) catch return ParseError.OutOfMemory;
                left = p.pool.pushExpr(Expr{
                    QuestionFallback: QuestionFallbackExpr{ expr: left, fallback: fb, is_return_fallback: false },
                }) catch return ParseError.OutOfMemory;
            } else if (p.check(TokenKind.Break)) {
                const sp = (p.bump()?).span;
                const fb = p.pool.pushExpr(Expr{ Break: SpanOptExpr{ span: sp, value: NO_NODE } }) catch return ParseError.OutOfMemory;
                left = p.pool.pushExpr(Expr{
                    QuestionFallback: QuestionFallbackExpr{ expr: left, fallback: fb, is_return_fallback: false },
                }) catch return ParseError.OutOfMemory;
            } else if (p.check(TokenKind.Return)) {
                const sp = (p.bump()?).span;
                const fb = parseReturnRhs(p, sp)?;
                left = p.pool.pushExpr(Expr{
                    QuestionFallback: QuestionFallbackExpr{ expr: left, fallback: fb, is_return_fallback: true },
                }) catch return ParseError.OutOfMemory;
            } else if (p.check(TokenKind.LBrace)) {
                const blk = parseBlock(p)?;
                const lbid = p.pool.pushLabeledBlock(LabeledBlockExpr{ label: null, block: blk }) catch return ParseError.OutOfMemory;
                const fb = p.pool.pushExpr(Expr{ LabeledBlock: lbid }) catch return ParseError.OutOfMemory;
                left = p.pool.pushExpr(Expr{
                    QuestionFallback: QuestionFallbackExpr{ expr: left, fallback: fb, is_return_fallback: false },
                }) catch return ParseError.OutOfMemory;
            } else if (isQuestionFallbackStart(p.peekKind())) {
                const fb = parseExpr(p)?;
                left = p.pool.pushExpr(Expr{
                    QuestionFallback: QuestionFallbackExpr{ expr: left, fallback: fb, is_return_fallback: false },
                }) catch return ParseError.OutOfMemory;
            } else {
                left = p.pool.pushExpr(Expr{ Question: left }) catch return ParseError.OutOfMemory;
            }
            continue;
        }
        if (k == TokenKind.QuestionQuestion) {
            * = p.bump()?;
            const right = parseOrelseRhs(p, true)?;
            left = p.pool.pushExpr(Expr{
                NullCoalesce: NullCoalesceExpr{ left: left, right: right },
            }) catch return ParseError.OutOfMemory;
            continue;
        }
        if (k == TokenKind.Catch) {
            left = parseCatchPostfix(p, left)?;
            continue;
        }
        if (k == TokenKind.LBracket) {
            left = parseBracketPostfix(p, left)?;
            continue;
        }
        if (k == TokenKind.FatArrow) {
            if (p.in_match_guard) break;
            const lnode = p.pool.getExpr(left);
            let can_arrow = false;
            switch (lnode) {
                .Ident => { can_arrow = true; },
                .Array => { can_arrow = true; },
                else => {},
            }
            if (!can_arrow) break;
            * = p.bump()?;
            let body = ArrowBody{ Expr: NO_NODE };
            if (p.check(TokenKind.LBrace)) {
                body = ArrowBody{ Block: parseBlock(p)? };
            } else {
                body = ArrowBody{ Expr: parseExpr(p)? };
            }
            let pats = ManagedVec<u32>.init(p.alloc);
            switch (lnode) {
                .Ident id => {
                    const pid = p.pool.pushPattern(Pattern{ Ident: id }) catch return ParseError.OutOfMemory;
                    pats.push(pid) catch return ParseError.OutOfMemory;
                },
                .Array arange => {
                    const eids = p.pool.getIdSlice(arange);
                    let i: usize = 0;
                    while (i < eids.len) : (i += 1) {
                        const en = p.pool.getExpr(eids[i]);
                        switch (en) {
                            .Ident id => {
                                const pid = p.pool.pushPattern(Pattern{ Ident: id }) catch return ParseError.OutOfMemory;
                                pats.push(pid) catch return ParseError.OutOfMemory;
                            },
                            else => {
                                const pid = p.pool.pushPattern(Pattern.Wildcard) catch return ParseError.OutOfMemory;
                                pats.push(pid) catch return ParseError.OutOfMemory;
                            },
                        }
                    }
                },
                else => {},
            }
            const prange = p.pool.pushIdList(pats.asSlice()) catch return ParseError.OutOfMemory;
            const aid = p.pool.pushArrowExpr(ArrowExpr{
                span: Span.new(p.pool.exprSpan(left).start, p.peekSpan().end),
                is_async: false,
                params: prange,
                return_type: NO_NODE,
                body: body,
            }) catch return ParseError.OutOfMemory;
            left = p.pool.pushExpr(Expr{ Arrow: aid }) catch return ParseError.OutOfMemory;
            continue;
        }
        if (k == TokenKind.As) {
            * = p.bump()?;
            const target_ty = parseType(p)?;
            left = p.pool.pushExpr(Expr{
                Cast: CastExpr{
                    span: Span.new(p.pool.exprSpan(left).start, p.peekSpan().end),
                    expr: left,
                    target_ty: target_ty,
                },
            }) catch return ParseError.OutOfMemory;
            continue;
        }
        if (k == TokenKind.Ident and std.mem.eql(u8, p.tokenText(p.peek()), "orelse")) {
            * = p.bump()?;
            const right = parseOrelseRhs(p, false)?;
            left = p.pool.pushExpr(Expr{
                NullCoalesce: NullCoalesceExpr{ left: left, right: right },
            }) catch return ParseError.OutOfMemory;
            continue;
        }
        break;
    }

    // Binary / compound-assignment / range Pratt loop
    while (!p.isAtEnd()) {
        const k = p.peekKind();
        if (inner_op := peekCompoundAssignOp(k)) {
            if (1 < min_prec) break;
            * = p.bump()?;
            const right = parseExprMinPrec(p, 1)?;
            const start = p.pool.exprSpan(left).start;
            const end = exprRightSpan(p, right).end;
            const desugared_rhs = p.pool.pushExpr(Expr{
                Bin: BinExpr{ span: Span.new(start, end), op: inner_op, left: left, right: right },
            }) catch return ParseError.OutOfMemory;
            left = p.pool.pushExpr(Expr{
                Bin: BinExpr{ span: Span.new(start, end), op: BinaryOp.Assign, left: left, right: desugared_rhs },
            }) catch return ParseError.OutOfMemory;
            continue;
        }
        if (k == TokenKind.QuestionQuestionAssign) {
            if (1 < min_prec) break;
            * = p.bump()?;
            const right = parseExprMinPrec(p, 1)?;
            const start = p.pool.exprSpan(left).start;
            const end = exprRightSpan(p, right).end;
            const desugared_rhs = p.pool.pushExpr(Expr{
                NullCoalesce: NullCoalesceExpr{ left: left, right: right },
            }) catch return ParseError.OutOfMemory;
            left = p.pool.pushExpr(Expr{
                Bin: BinExpr{ span: Span.new(start, end), op: BinaryOp.Assign, left: left, right: desugared_rhs },
            }) catch return ParseError.OutOfMemory;
            continue;
        }
        if (k == TokenKind.DotDot or k == TokenKind.DotDotEq) {
            const nk = p.peekKindAt(1);
            if (nk == TokenKind.RBracket or nk == TokenKind.Colon) break;
            const range_prec: u8 = 9;
            if (range_prec < min_prec) break;
            const inclusive = k == TokenKind.DotDotEq;
            * = p.bump()?;
            const right = parseExprMinPrec(p, range_prec + 1)?;
            const start = p.pool.exprSpan(left).start;
            const end = exprRightSpan(p, right).end;
            left = p.pool.pushExpr(Expr{
                Range: RangeExpr{ span: Span.new(start, end), start: left, end: right, inclusive: inclusive },
            }) catch return ParseError.OutOfMemory;
            continue;
        }
        const op_opt = peekBinaryOp(p);
        if (op := op_opt) {
            const prec = opPrecedence(op);
            if (prec < min_prec) break;
            * = p.bump()?;
            if (op == BinaryOp.Repeat) {
                * = p.bump()?;
            }
            const is_pipe = op == BinaryOp.Pipe;
            if (is_pipe) p.in_pipeline_rhs += 1;
            let right: ExprId = NO_NODE;
            if (op == BinaryOp.LogicalOr and p.check(TokenKind.Continue)) {
                const sp = (p.bump()?).span;
                right = p.pool.pushExpr(Expr{ Continue: sp }) catch return ParseError.OutOfMemory;
            } else if (op == BinaryOp.LogicalOr and p.check(TokenKind.Break)) {
                const sp = (p.bump()?).span;
                right = p.pool.pushExpr(Expr{ Break: SpanOptExpr{ span: sp, value: NO_NODE } }) catch return ParseError.OutOfMemory;
            } else if (op == BinaryOp.LogicalOr and p.check(TokenKind.Return)) {
                const sp = (p.bump()?).span;
                right = parseReturnRhs(p, sp)?;
            } else {
                right = parseExprMinPrec(p, prec + 1) catch (e) {
                    if (is_pipe) p.in_pipeline_rhs -= 1;
                    return e;
                };
            }
            if (is_pipe) p.in_pipeline_rhs -= 1;
            const start = p.pool.exprSpan(left).start;
            const end = exprRightSpan(p, right).end;
            if (op == BinaryOp.Assign) {
                const lnode = p.pool.getExpr(left);
                switch (lnode) {
                    .Ident id => {
                        if (std.mem.eql(u8, p.pool.identText(p.source, id), "_")) {
                            p.pushDiag(
                                "E0120",
                                "cannot use '_ = ...' to discard expression result; '_' is reserved for the current instance receiver",
                                id.span,
                                "in CP, '_' exclusively represents the current struct/class/enum instance ('self'/'this'). Using '_ = expr' causes severe ambiguity inside methods.",
                                "use '* = expr;' to discard return values.",
                                "replace '_ = ...;' with '* = ...;'",
                            )?;
                        }
                    },
                    else => {},
                }
            }
            left = p.pool.pushExpr(Expr{
                Bin: BinExpr{ span: Span.new(start, end), op: op, left: left, right: right },
            }) catch return ParseError.OutOfMemory;
            continue;
        }
        break;
    }
    return left;
}

// ============================================================================
// Postfix-Only Expression Parser (for unary prefix operands)
// ============================================================================

pub fn parsePostfixExpr(p: *Parser): ParseError!ExprId {
    let left = parsePrimary(p)?;
    while (!p.isAtEnd()) {
        const k = p.peekKind();
        if (k == TokenKind.Less) {
            const gcall = tryParseDirectGenericCall(p, left)?;
            if (gcall != NO_NODE) {
                left = gcall;
                continue;
            }
            break;
        }
        if (k == TokenKind.LParen or k == TokenKind.Bang) {
            if (hasNewlineBetween(p, p.prev_token_end, p.peekSpan().start)) break;
            let is_comptime = false;
            if (k == TokenKind.Bang) {
                if (p.checkAt(1, TokenKind.LParen)) {
                    * = p.bump()?;
                    is_comptime = true;
                } else {
                    break;
                }
            }
            * = p.expect(TokenKind.LParen)?;
            const args = parseDelimitedExprList(p, TokenKind.RParen)?;
            const call_start = p.pool.exprSpan(left).start;
            const end = (p.expect(TokenKind.RParen)?).end;
            const prev_callee = left;
            left = p.pool.pushExpr(Expr{
                Call: CallExpr{
                    span: Span.new(call_start, end),
                    callee: prev_callee,
                    args: args,
                    is_comptime: is_comptime,
                },
            }) catch return ParseError.OutOfMemory;
            if (looksLikeCallStructLitBrace(p, prev_callee)) {
                left = parseCallStructLit(p, call_start, end)?;
            }
            continue;
        }
        if (k == TokenKind.QuestionDot) {
            left = parseOptDotPostfix(p, left)?;
            continue;
        }
        if (k == TokenKind.DotQuestion) {
            * = p.bump()?;
            left = p.pool.pushExpr(Expr{ Unwrap: left }) catch return ParseError.OutOfMemory;
            continue;
        }
        if (k == TokenKind.Dot) {
            left = parseDotPostfix(p, left)?;
            continue;
        }
        if (k == TokenKind.LBracket) {
            left = parseBracketPostfix(p, left)?;
            continue;
        }
        if (k == TokenKind.Question) {
            const nk = p.peekKindAt(1);
            if (nk == TokenKind.Bang or nk == TokenKind.Continue or nk == TokenKind.Break or
                nk == TokenKind.Return or nk == TokenKind.LBrace or isQuestionFallbackStart(nk)) {
                break;
            }
            const q_span = (p.bump()?).span;
            const lnode = p.pool.getExpr(left);
            switch (lnode) {
                .TypeVal tv => {
                    const opt_ty = p.pool.pushType(TypeNode{ Optional: tv.target_ty }) catch return ParseError.OutOfMemory;
                    left = p.pool.pushExpr(Expr{
                        TypeVal: TypeSpanExpr{ span: Span.new(tv.span.start, q_span.end), target_ty: opt_ty },
                    }) catch return ParseError.OutOfMemory;
                },
                else => {
                    left = p.pool.pushExpr(Expr{ Question: left }) catch return ParseError.OutOfMemory;
                },
            }
            continue;
        }
        if (k == TokenKind.Ident and std.mem.eql(u8, p.tokenText(p.peek()), "orelse")) {
            * = p.bump()?;
            const right = parseOrelseRhs(p, false)?;
            left = p.pool.pushExpr(Expr{
                NullCoalesce: NullCoalesceExpr{ left: left, right: right },
            }) catch return ParseError.OutOfMemory;
            continue;
        }
        break;
    }
    return left;
}
