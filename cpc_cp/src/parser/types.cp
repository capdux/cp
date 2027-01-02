// cpc_cp/src/parser/types.cp
// Complete 1:1 lossless CP type parser matching cpc/src/parser/types.rs + generic params/args.
// Exports: parseType, parseTypePrimary, parseGenericParams, parseGenericArgs, isGenericCallAhead,
//          parsePostfixTypeModifiers, parseFnTypeSig, isTypeStart, typeToStr.

import std from "std";
import { OwnedBytes, ManagedVec } from "cap:col";
import { Span, NO_NODE } from "../span.cp";
import { Token, TokenKind } from "../token.cp";
import {
    StrRef, IdRange, Ident, TypeId,
    ErrorType, ArraySize, FixedArrayType, TypePair, FnType,
    ResultTypeNode, BorrowTypeNode, RawPtrType, SentinelType,
    AlignedType, ConditionalType, TypeNode,
    Field, MetaItem, MetaArg,
    GenericTypeParam, GenericConstParam, GenericParam
} from "../ast.cp";
import { Parser, ParseError } from "./state.cp";
import { parseExpr } from "./expr.cp";
import {
    PtrQuals, isTypeStart as isTypeStartExt, isUpperStart, trimAsciiSlice,
    isLifetimeTargetStart, isScalarOrIdentLifetimeTarget, isSliceElemStart,
    isFixedArrayElemProbe, consumeTrailingPtrBangOpt,
    appendUsize, isErrorTypeRhsStart, parseErrorTypeRhs,
    parsePtrQualifiers, applyPtrQualifiers, parseInlineContainerRaw,
    appendBalancedDelim, appendTypeChainSuffix, parseSentinelToken,
    isTypeOptional, unwrapOptionalType, typeToStr as typeToStrExt
} from "./types_ext.cp";

pub fn isTypeStart(kind: TokenKind): bool {
    return isTypeStartExt(kind);
}

pub fn typeToStr(p: *Parser, ty_id: TypeId, out: *OwnedBytes): ParseError!void {
    return typeToStrExt(p, ty_id, out);
}

fn pushTy(p: *Parser, node: TypeNode): ParseError!TypeId {
    return p.pool.pushType(node) catch return ParseError.OutOfMemory;
}

pub fn parsePostfixTypeModifiers(p: *Parser, start_ty: TypeId): ParseError!TypeId {
    let ty = start_ty;
    while (true) {
        if (p.check(TokenKind.Question)) {
            * = p.bump()?;
            const cur_node = p.pool.getType(ty);
            switch (cur_node) {
                .Void => {
                    const v = pushTy(p, TypeNode.Void)?;
                    ty = pushTy(p, TypeNode{ ErrorUnion: v })?;
                },
                else => {
                    ty = pushTy(p, TypeNode{ Optional: ty })?;
                },
            }
        } else if (p.check(TokenKind.Bang)) {
            if (p.checkAt(1, TokenKind.Question)) {
                const cur_node = p.pool.getType(ty);
                const is_cstr = switch (cur_node) {
                    .CStr => true,
                    else => false,
                };
                if (is_cstr) {
                    * = p.bump()?;
                    * = p.bump()?;
                    ty = pushTy(p, TypeNode{ Optional: ty })?;
                    continue;
                }
            }
            break;
        } else if (p.check(TokenKind.LBracket)) {
            * = p.bump()?;
            if (p.check(TokenKind.RBracket)) {
                * = p.bump()?;
                ty = pushTy(p, TypeNode{ Array: ty })?;
            } else if (p.check(TokenKind.IntLiteral)) {
                const n_tok = p.bump()?;
                * = p.expect(TokenKind.RBracket)?;
                ty = pushTy(p, TypeNode{
                    FixedArray: FixedArrayType{
                        elem: ty,
                        size: ArraySize{ Literal: n_tok.int_val as usize },
                    },
                })?;
            } else if (p.check(TokenKind.Ident)) {
                const id = p.parseIdent()?;
                if (p.check(TokenKind.Dot)) {
                    const s_start = id.span.start;
                    let s_end = id.span.end;
                    while (p.check(TokenKind.Dot)) {
                        * = p.bump()?;
                        const seg = p.parseIdent()?;
                        s_end = seg.span.end;
                    }
                    * = p.expect(TokenKind.RBracket)?;
                    const expr_ref = p.internSlice(Span.new(s_start, s_end).slice(p.source))?;
                    ty = pushTy(p, TypeNode{
                        FixedArray: FixedArrayType{
                            elem: ty,
                            size: ArraySize{ Expr: expr_ref },
                        },
                    })?;
                } else {
                    * = p.expect(TokenKind.RBracket)?;
                    ty = pushTy(p, TypeNode{
                        FixedArray: FixedArrayType{
                            elem: ty,
                            size: ArraySize{ Ident: id },
                        },
                    })?;
                }
            } else {
                * = p.expect(TokenKind.RBracket)?;
                ty = pushTy(p, TypeNode{ Array: ty })?;
            }
        } else {
            break;
        }
    }
    return ty;
}

pub fn parseFnTypeSig(p: *Parser, is_c: bool): ParseError!TypeId {
    * = p.expect(TokenKind.Fn)?;
    return parseFnTypeSigBody(p, is_c);
}

fn parseFnTypeSigBody(p: *Parser, is_c_in: bool): ParseError!TypeId {
    let is_c = is_c_in;
    * = p.expect(TokenKind.LParen)?;
    let param_types = ManagedVec<u32>.init(p.alloc);
    while (!p.check(TokenKind.RParen) and !p.isAtEnd()) {
        let is_comptime = false;
        let is_noalias = false;
        while (true) {
            if (p.check(TokenKind.Ident)) {
                const txt = p.tokenText(p.peek());
                const nk = p.peekKindAt(1);
                const is_delim = (nk == TokenKind.Colon or nk == TokenKind.Comma or nk == TokenKind.RParen);
                if (std.mem.eql(u8, txt, "comptime") and !is_delim) {
                    * = p.bump()?;
                    is_comptime = true;
                    continue;
                }
                if (std.mem.eql(u8, txt, "noalias") and !is_delim) {
                    * = p.bump()?;
                    is_noalias = true;
                    continue;
                }
            }
            break;
        }
        if ((p.check(TokenKind.Ident) or p.check(TokenKind.ErrorKw)) and p.checkAt(1, TokenKind.Colon)) {
            * = p.bump()?; // name
            * = p.bump()?; // colon
        }
        let ty = parseType(p)?;
        if (is_comptime or is_noalias) {
            let buf = OwnedBytes.init(p.alloc);
            if (is_comptime) {
                buf.appendSlice("comptime ") catch return ParseError.OutOfMemory;
            }
            if (is_noalias) {
                buf.appendSlice("noalias ") catch return ParseError.OutOfMemory;
            }
            typeToStr(p, ty, &buf)?;
            const sym = p.internSlice(buf.asSlice())?;
            ty = pushTy(p, TypeNode{ Ref: Ident.new(p.peekSpan(), sym) })?;
        }
        param_types.push(ty) catch return ParseError.OutOfMemory;
        if (p.check(TokenKind.Comma)) {
            * = p.bump()?;
        }
    }
    * = p.expect(TokenKind.RParen)?;

    if (p.check(TokenKind.Ident) and std.mem.eql(u8, p.tokenText(p.peek()), "callconv")) {
        * = p.bump()?;
        if (p.check(TokenKind.LParen)) {
            * = p.bump()?;
            let conv = OwnedBytes.init(p.alloc);
            let depth: usize = 1;
            while (depth > 0 and !p.isAtEnd()) {
                const tk = p.peekKind();
                if (tk == TokenKind.LParen) {
                    depth += 1;
                    conv.appendByte('(') catch return ParseError.OutOfMemory;
                    * = p.bump()?;
                } else if (tk == TokenKind.RParen) {
                    depth -= 1;
                    if (depth > 0) {
                        conv.appendByte(')') catch return ParseError.OutOfMemory;
                    }
                    * = p.bump()?;
                } else if (tk == TokenKind.Dot) {
                    conv.appendByte('.') catch return ParseError.OutOfMemory;
                    * = p.bump()?;
                } else if (tk == TokenKind.Ident) {
                    const tok = p.bump()?;
                    conv.appendSlice(p.tokenText(tok)) catch return ParseError.OutOfMemory;
                } else {
                    * = p.bump()?;
                }
            }
            const cs = conv.asSlice();
            if (std.mem.eql(u8, cs, ".c") or std.mem.eql(u8, cs, "c") or std.mem.eql(u8, cs, ".C") or std.mem.eql(u8, cs, "C")) {
                is_c = true;
            }
        }
    }

    let ret_ty: TypeId = NO_NODE;
    if (p.check(TokenKind.Colon) or p.check(TokenKind.Arrow)) {
        * = p.bump()?;
        ret_ty = parseType(p)?;
    } else if (isTypeStart(p.peekKind()) or p.check(TokenKind.LParen)) {
        ret_ty = parseType(p)?;
    } else {
        ret_ty = pushTy(p, TypeNode.Void)?;
    }
    const prange = p.pool.pushIdList(param_types.asSlice()) catch return ParseError.OutOfMemory;
    const fnt = FnType{ params: prange, ret: ret_ty };
    if (is_c) {
        return pushTy(p, TypeNode{ CFn: fnt });
    }
    return pushTy(p, TypeNode{ Fn: fnt });
}

fn parseStarType(p: *Parser): ParseError!TypeId {
    let depth: usize = 0;
    while (p.check(TokenKind.Star)) {
        * = p.bump()?;
        depth += 1;
    }
    if (p.check(TokenKind.Bang)) {
        * = p.bump()?;
        const any_ty = pushTy(p, TypeNode.Any)?;
        const rp = pushTy(p, TypeNode{ RawPtr: RawPtrType{ inner: any_ty, depth: depth } })?;
        return parsePostfixTypeModifiers(p, rp);
    }
    const pq = parsePtrQualifiers(p)?;
    const is_mut = !pq.has_const;
    if (p.check(TokenKind.Bang) and (pq.qual.isEmpty() or !is_mut)) {
        * = p.bump()?;
        const any_ty = pushTy(p, TypeNode.Any)?;
        const base_inner = if (is_mut) any_ty else applyPtrQualifiers(p, any_ty, PtrQuals{ qual: pq.qual, has_const: true })?;
        const rp = pushTy(p, TypeNode{ RawPtr: RawPtrType{ inner: base_inner, depth: depth } })?;
        return parsePostfixTypeModifiers(p, rp);
    }

    let lifetime_ids = ManagedVec<u32>.init(p.alloc);
    if (depth == 1) {
        if (p.check(TokenKind.LParen)) {
            const snap = p.save();
            p.suppress_errors = true;
            * = p.bump()?;
            let is_lifetime = true;
            let cand_ids = ManagedVec<u32>.init(p.alloc);
            while (!p.check(TokenKind.RParen) and !p.isAtEnd()) {
                if (p.check(TokenKind.Ident)) {
                    const id_tok = p.bump()?;
                    const sref = p.internToken(id_tok)?;
                    const sid = p.pool.pushStr(sref) catch return ParseError.OutOfMemory;
                    cand_ids.push(sid) catch return ParseError.OutOfMemory;
                    if (p.check(TokenKind.Pipe)) {
                        * = p.bump()?;
                    }
                    continue;
                }
                is_lifetime = false;
                break;
            }
            if (is_lifetime and p.check(TokenKind.RParen) and cand_ids.len > 0) {
                * = p.bump()?;
                if (isLifetimeTargetStart(p.peekKind())) {
                    p.suppress_errors = snap.suppress_errors;
                    let i: usize = 0;
                    while (i < cand_ids.len) : (i += 1) {
                        lifetime_ids.push(cand_ids.items[i]) catch return ParseError.OutOfMemory;
                    }
                } else {
                    p.restore(snap);
                }
            } else {
                p.restore(snap);
            }
        } else if (p.check(TokenKind.Ident)) {
            const snap = p.save();
            p.suppress_errors = true;
            const first_tok = p.bump()?;
            if (isScalarOrIdentLifetimeTarget(p.peekKind())) {
                p.suppress_errors = snap.suppress_errors;
                const sref = p.internToken(first_tok)?;
                const sid = p.pool.pushStr(sref) catch return ParseError.OutOfMemory;
                lifetime_ids.push(sid) catch return ParseError.OutOfMemory;
            } else {
                p.restore(snap);
            }
        }
    }

    const inner_is_paren = p.check(TokenKind.LParen);
    let inner = parseBaseType(p)?;
    if (p.check(TokenKind.Bang)) {
        const nk = p.peekKindAt(1);
        const is_raw_ptr_bang = match (nk) {
            TokenKind.LBrace,
            TokenKind.RBrace,
            TokenKind.Comma,
            TokenKind.RParen,
            TokenKind.RBracket,
            TokenKind.Semicolon,
            TokenKind.Assign,
            TokenKind.Bang,
            TokenKind.Pipe,
            TokenKind.Pipeline,
            TokenKind.Greater,
            TokenKind.Question,
            TokenKind.Eof => true,
            else => false,
        };
        if (is_raw_ptr_bang) {
            * = p.bump()?;
            let has_unparen_opt = false;
            if (!inner_is_paren and isTypeOptional(p, inner)) {
                inner = unwrapOptionalType(p, inner);
                has_unparen_opt = true;
            }
            let wrapped = inner;
            if (!pq.qual.isEmpty()) {
                wrapped = applyPtrQualifiers(p, inner, PtrQuals{ qual: pq.qual, has_const: !is_mut })?;
            } else if (!is_mut) {
                const needs_aligned_const = inner != NO_NODE and switch (p.pool.getType(inner)) {
                    .Array, .BorrowType => true,
                    else => false,
                };
                if (needs_aligned_const) {
                    const qref = p.internSlice("const ")?;
                    wrapped = pushTy(p, TypeNode{
                        Aligned: AlignedType{ qual: qref, inner: inner },
                    })?;
                } else {
                    wrapped = pushTy(p, TypeNode{
                        BorrowType: BorrowTypeNode{ inner: inner, is_mut: false, lifetimes: IdRange.empty() },
                    })?;
                }
            }
            let ty = pushTy(p, TypeNode{ RawPtr: RawPtrType{ inner: wrapped, depth: depth } })?;
            if (has_unparen_opt) {
                ty = pushTy(p, TypeNode{ Optional: ty })?;
            }
            return parsePostfixTypeModifiers(p, ty);
        }
    }

    let has_unparen_opt = false;
    if (!inner_is_paren and isTypeOptional(p, inner)) {
        inner = unwrapOptionalType(p, inner);
        has_unparen_opt = true;
    }
    let ty = if (!pq.qual.isEmpty()) applyPtrQualifiers(p, inner, PtrQuals{ qual: pq.qual, has_const: !is_mut })? else inner;
    const lt_range = p.pool.pushIdList(lifetime_ids.asSlice()) catch return ParseError.OutOfMemory;
    let idx: usize = 0;
    while (idx < depth) : (idx += 1) {
        ty = pushTy(p, TypeNode{
            BorrowType: BorrowTypeNode{
                inner: ty,
                is_mut: if (idx == 0) is_mut else true,
                lifetimes: if (idx == 0) lt_range else IdRange.empty(),
            },
        })?;
    }
    if (has_unparen_opt) {
        ty = pushTy(p, TypeNode{ Optional: ty })?;
    }
    return parsePostfixTypeModifiers(p, ty);
}

fn parseAmpersandType(p: *Parser): ParseError!TypeId {
    * = p.bump()?; // '&'
    let is_mut = false;
    let lifetime_ids = ManagedVec<u32>.init(p.alloc);
    if (p.check(TokenKind.Mut)) {
        * = p.bump()?;
        is_mut = true;
    }
    if (p.check(TokenKind.LParen)) {
        * = p.bump()?;
        while (!p.check(TokenKind.RParen) and !p.isAtEnd()) {
            const id = p.parseIdent()?;
            const sid = p.pool.pushStr(id.sym) catch return ParseError.OutOfMemory;
            lifetime_ids.push(sid) catch return ParseError.OutOfMemory;
            if (p.check(TokenKind.Pipe)) {
                * = p.bump()?;
            }
        }
        * = p.expect(TokenKind.RParen)?;
        if (p.check(TokenKind.Mut)) {
            * = p.bump()?;
            is_mut = true;
        }
    } else if (p.check(TokenKind.Ident)) {
        const snap = p.save();
        p.suppress_errors = true;
        const first_tok = p.bump()?;
        if (p.check(TokenKind.Mut)) {
            * = p.bump()?;
            p.suppress_errors = snap.suppress_errors;
            is_mut = true;
            const sref = p.internToken(first_tok)?;
            const sid = p.pool.pushStr(sref) catch return ParseError.OutOfMemory;
            lifetime_ids.push(sid) catch return ParseError.OutOfMemory;
        } else if (isScalarOrIdentLifetimeTarget(p.peekKind())) {
            p.suppress_errors = snap.suppress_errors;
            const sref = p.internToken(first_tok)?;
            const sid = p.pool.pushStr(sref) catch return ParseError.OutOfMemory;
            lifetime_ids.push(sid) catch return ParseError.OutOfMemory;
        } else {
            p.restore(snap);
        }
    }
    const inner_is_paren = p.check(TokenKind.LParen);
    let inner = parseBaseType(p)?;
    let has_unparen_opt = false;
    if (!inner_is_paren and isTypeOptional(p, inner)) {
        inner = unwrapOptionalType(p, inner);
        has_unparen_opt = true;
    }
    const lt_range = p.pool.pushIdList(lifetime_ids.asSlice()) catch return ParseError.OutOfMemory;
    let ty = pushTy(p, TypeNode{
        BorrowType: BorrowTypeNode{ inner: inner, is_mut: is_mut, lifetimes: lt_range },
    })?;
    if (has_unparen_opt) {
        ty = pushTy(p, TypeNode{ Optional: ty })?;
    }
    return parsePostfixTypeModifiers(p, ty);
}

fn parseBracketType(p: *Parser): ParseError!TypeId {
    const snap = p.save();
    * = p.bump()?; // '['

    // Branch 1: [*]T, [*c]T, [*c:0]T, [*:0]T
    if (p.check(TokenKind.Star)) {
        * = p.bump()?;
        if (p.check(TokenKind.RBracket)) {
            * = p.bump()?;
            const pq = parsePtrQualifiers(p)?;
            const elem_is_paren = p.check(TokenKind.LParen);
            let elem_ty = if (p.check(TokenKind.Bang)) blk: {
                * = p.bump()?;
                break :blk pushTy(p, TypeNode.Any)?;
            } else parseBaseType(p)?;
            let has_elem_opt = false;
            if (!elem_is_paren and isTypeOptional(p, elem_ty)) {
                elem_ty = unwrapOptionalType(p, elem_ty);
                has_elem_opt = true;
            }
            elem_ty = applyPtrQualifiers(p, elem_ty, pq)?;
            const is_opt = consumeTrailingPtrBangOpt(p)?;
            let ty = pushTy(p, TypeNode{ ManyRawPtr: elem_ty })?;
            if (is_opt or has_elem_opt) {
                ty = pushTy(p, TypeNode{ Optional: ty })?;
            }
            return parsePostfixTypeModifiers(p, ty);
        } else if (p.check(TokenKind.Ident) and std.mem.eql(u8, p.tokenText(p.peek()), "c")) {
            * = p.bump()?;
            if (p.check(TokenKind.Colon)) {
                * = p.bump()?;
                const sentinel = parseSentinelToken(p)?;
                * = p.expect(TokenKind.RBracket)?;
                const pq = parsePtrQualifiers(p)?;
                const elem_is_paren = p.check(TokenKind.LParen);
                let elem_ty = parseBaseType(p)?;
                const is_opt = consumeTrailingPtrBangOpt(p)?;
                let has_elem_opt = false;
                if (!elem_is_paren and isTypeOptional(p, elem_ty)) {
                    elem_ty = unwrapOptionalType(p, elem_ty);
                    has_elem_opt = true;
                }
                elem_ty = applyPtrQualifiers(p, elem_ty, pq)?;
                let ty = pushTy(p, TypeNode{ SentinelPtr: SentinelType{ inner: elem_ty, sentinel: sentinel } })?;
                if (is_opt or has_elem_opt) {
                    ty = pushTy(p, TypeNode{ Optional: ty })?;
                }
                return parsePostfixTypeModifiers(p, ty);
            } else if (p.check(TokenKind.RBracket)) {
                * = p.bump()?;
                const pq = parsePtrQualifiers(p)?;
                const elem_is_paren = p.check(TokenKind.LParen);
                let elem_ty = parseBaseType(p)?;
                let has_elem_opt = false;
                if (!elem_is_paren and isTypeOptional(p, elem_ty)) {
                    elem_ty = unwrapOptionalType(p, elem_ty);
                    has_elem_opt = true;
                }
                elem_ty = applyPtrQualifiers(p, elem_ty, pq)?;
                const is_opt = consumeTrailingPtrBangOpt(p)?;
                let ty = pushTy(p, TypeNode{ CPtr: elem_ty })?;
                if (is_opt or has_elem_opt) {
                    ty = pushTy(p, TypeNode{ Optional: ty })?;
                }
                return parsePostfixTypeModifiers(p, ty);
            }
        } else if (p.check(TokenKind.Colon)) {
            * = p.bump()?;
            const sentinel = parseSentinelToken(p)?;
            * = p.expect(TokenKind.RBracket)?;
            const pq = parsePtrQualifiers(p)?;
            const elem_is_paren = p.check(TokenKind.LParen);
            let elem_ty = parseBaseType(p)?;
            const is_opt = consumeTrailingPtrBangOpt(p)?;
            let has_elem_opt = false;
            if (!elem_is_paren and isTypeOptional(p, elem_ty)) {
                elem_ty = unwrapOptionalType(p, elem_ty);
                has_elem_opt = true;
            }
            elem_ty = applyPtrQualifiers(p, elem_ty, pq)?;
            let ty = pushTy(p, TypeNode{ SentinelPtr: SentinelType{ inner: elem_ty, sentinel: sentinel } })?;
            if (is_opt or has_elem_opt) {
                ty = pushTy(p, TypeNode{ Optional: ty })?;
            }
            return parsePostfixTypeModifiers(p, ty);
        }
    }

    // Branch 2: [N]T, [IDENT]T, [a.b]T, [N + 1]T, [N]const T
    p.restore(snap);
    const lbr_tok = p.bump()?; // '['
    const lbr_span = lbr_tok.span;
    if (p.check(TokenKind.IntLiteral) or p.check(TokenKind.Ident)) {
        const size_tok = p.bump()?;
        let expr_end = size_tok.span.end;
        let is_lit = (size_tok.kind == TokenKind.IntLiteral);
        let array_size = if (is_lit)
            ArraySize{ Literal: size_tok.int_val as usize }
        else
            ArraySize{ Ident: Ident.new(size_tok.span, p.internToken(size_tok)?) };
        let size_ok = true;
        if (!is_lit and p.check(TokenKind.Dot)) {
            while (p.check(TokenKind.Dot)) {
                * = p.bump()?;
                if (p.check(TokenKind.Ident)) {
                    const seg_tok = p.bump()?;
                    expr_end = seg_tok.span.end;
                } else {
                    size_ok = false;
                    break;
                }
            }
            if (size_ok) {
                const sref = p.internSlice(Span.new(size_tok.span.start, expr_end).slice(p.source))?;
                array_size = ArraySize{ Expr: sref };
            }
        }
        const op_k = p.peekKind();
        const is_arith = match (op_k) {
            TokenKind.Plus, TokenKind.Minus, TokenKind.Star, TokenKind.Slash,
            TokenKind.Percent, TokenKind.Shl, TokenKind.Shr => true,
            else => false,
        };
        if (size_ok and is_arith) {
            let depth: usize = 0;
            while (!p.isAtEnd()) {
                const k = p.peekKind();
                if (k == TokenKind.RBracket and depth == 0) break;
                if ((k == TokenKind.Comma or k == TokenKind.Semicolon) and depth == 0) {
                    size_ok = false;
                    break;
                }
                const t = p.bump()?;
                if (t.kind == TokenKind.LBracket or t.kind == TokenKind.LParen) {
                    depth += 1;
                } else if (t.kind == TokenKind.RBracket or t.kind == TokenKind.RParen) {
                    if (depth == 0) {
                        size_ok = false;
                        break;
                    }
                    depth -= 1;
                }
                expr_end = t.span.end;
            }
            if (size_ok and depth == 0) {
                const sref = p.internSlice(Span.new(size_tok.span.start, expr_end).slice(p.source))?;
                array_size = ArraySize{ Expr: sref };
            } else {
                size_ok = false;
            }
        }
        if (size_ok and p.check(TokenKind.RBracket)) {
            * = p.bump()?;
            const nk = p.peekKind();
            const cannot_start_elem = match (nk) {
                TokenKind.Comma, TokenKind.RParen, TokenKind.RBracket, TokenKind.RBrace,
                TokenKind.Semicolon, TokenKind.Assign, TokenKind.Colon, TokenKind.FatArrow,
                TokenKind.LBrace, TokenKind.Greater, TokenKind.Shr, TokenKind.Pipe,
                TokenKind.Pipeline, TokenKind.Eof => true,
                else => false,
            };
            if (is_lit or !cannot_start_elem) {
                let has_const = false;
                if (p.check(TokenKind.Const)) {
                    * = p.bump()?;
                    has_const = true;
                }
                const elem_ty = if (p.check(TokenKind.Bang)) blk: {
                    * = p.bump()?;
                    break :blk pushTy(p, TypeNode.Any)?;
                } else parseBaseType(p)?;
                let ty: TypeId = NO_NODE;
                if (has_const) {
                    let buf = OwnedBytes.init(p.alloc);
                    buf.appendByte('[') catch return ParseError.OutOfMemory;
                    buf.appendSlice(Span.new(size_tok.span.start, expr_end).slice(p.source)) catch return ParseError.OutOfMemory;
                    buf.appendSlice("]const ") catch return ParseError.OutOfMemory;
                    typeToStr(p, elem_ty, &buf)?;
                    const sym = p.internSlice(buf.asSlice())?;
                    ty = pushTy(p, TypeNode{ Ref: Ident.new(lbr_span, sym) })?;
                } else {
                    ty = pushTy(p, TypeNode{ FixedArray: FixedArrayType{ elem: elem_ty, size: array_size } })?;
                }
                return parsePostfixTypeModifiers(p, ty);
            }
        }
    }

    // Branch 3: [:0]const T, []T, []const T, [@builtin]T, [T; N], [T1, T2]
    p.restore(snap);
    * = p.bump()?; // '['

    if (p.check(TokenKind.Colon)) {
        * = p.bump()?;
        const sentinel = parseSentinelToken(p)?;
        * = p.expect(TokenKind.RBracket)?;
        let has_const = false;
        if (p.check(TokenKind.Const)) {
            * = p.bump()?;
            has_const = true;
        }
        const elem_is_paren = p.check(TokenKind.LParen);
        let elem_ty = parseBaseType(p)?;
        const is_opt = consumeTrailingPtrBangOpt(p)?;
        let has_elem_opt = false;
        if (!elem_is_paren and isTypeOptional(p, elem_ty)) {
            elem_ty = unwrapOptionalType(p, elem_ty);
            has_elem_opt = true;
        }
        let s_val = sentinel;
        if (has_const) {
            let buf = OwnedBytes.init(p.alloc);
            buf.appendSlice(p.pool.strSlice(p.source, sentinel)) catch return ParseError.OutOfMemory;
            buf.appendSlice(":const") catch return ParseError.OutOfMemory;
            s_val = p.internSlice(buf.asSlice())?;
        }
        let ty = pushTy(p, TypeNode{ SentinelSlice: SentinelType{ inner: elem_ty, sentinel: s_val } })?;
        if (is_opt or has_elem_opt) {
            ty = pushTy(p, TypeNode{ Optional: ty })?;
        }
        return parsePostfixTypeModifiers(p, ty);
    }

    if (p.check(TokenKind.RBracket)) {
        * = p.bump()?;
        const pq = parsePtrQualifiers(p)?;
        if (!pq.qual.isEmpty() or pq.has_const or isSliceElemStart(p.peekKind())) {
            const elem_ty = parseBaseType(p)?;
            let ty: TypeId = NO_NODE;
            if (!pq.qual.isEmpty()) {
                const qual_elem = applyPtrQualifiers(p, elem_ty, pq)?;
                ty = pushTy(p, TypeNode{ Array: qual_elem })?;
            } else if (pq.has_const) {
                const arr_ty = pushTy(p, TypeNode{ Array: elem_ty })?;
                ty = pushTy(p, TypeNode{
                    BorrowType: BorrowTypeNode{ inner: arr_ty, is_mut: false, lifetimes: IdRange.empty() },
                })?;
            } else {
                ty = pushTy(p, TypeNode{ Array: elem_ty })?;
            }
            return parsePostfixTypeModifiers(p, ty);
        }
        const empty_tup = pushTy(p, TypeNode{ Tuple: IdRange.empty() })?;
        return parsePostfixTypeModifiers(p, empty_tup);
    }

    if (p.check(TokenKind.At)) {
        const at_snap = p.save();
        p.suppress_errors = true;
        let depth: usize = 0;
        let found_rb = false;
        while (!p.isAtEnd()) {
            const k = p.peekKind();
            if (k == TokenKind.RBracket and depth == 0) {
                * = p.bump() catch break;
                found_rb = true;
                break;
            }
            if (k == TokenKind.LBracket or k == TokenKind.LParen) {
                depth += 1;
            } else if (k == TokenKind.RBracket or k == TokenKind.RParen) {
                if (depth > 0) depth -= 1;
            }
            * = p.bump() catch break;
        }
        const matched = found_rb and isFixedArrayElemProbe(p);
        p.restore(at_snap);
        if (matched) {
            let has_start = false;
            let start_pos: u32 = 0;
            let end_pos: u32 = 0;
            let bdepth: usize = 0;
            while (!p.isAtEnd()) {
                if (p.check(TokenKind.RBracket) and bdepth == 0) break;
                const tok = p.bump()?;
                if (!has_start) {
                    start_pos = tok.span.start;
                    has_start = true;
                }
                end_pos = tok.span.end;
                if (tok.kind == TokenKind.LBracket) {
                    bdepth += 1;
                } else if (tok.kind == TokenKind.RBracket) {
                    if (bdepth > 0) bdepth -= 1;
                }
            }
            const expr_ref = if (has_start) p.internSlice(Span.new(start_pos, end_pos).slice(p.source))? else StrRef.empty();
            * = p.expect(TokenKind.RBracket)?;
            const elem_ty = parseBaseType(p)?;
            const ty = pushTy(p, TypeNode{ FixedArray: FixedArrayType{ elem: elem_ty, size: ArraySize{ Expr: expr_ref } } })?;
            return parsePostfixTypeModifiers(p, ty);
        }
    }

    const first = parseType(p)?;
    if (p.check(TokenKind.Semicolon)) {
        * = p.bump()?;
        let sz = ArraySize{ Literal: 0 };
        if (p.check(TokenKind.IntLiteral)) {
            const nt = p.bump()?;
            sz = ArraySize{ Literal: nt.int_val as usize };
        } else if (p.check(TokenKind.Ident)) {
            const id = p.parseIdent()?;
            if (p.check(TokenKind.RBracket)) {
                sz = ArraySize{ Ident: id };
            } else {
                let buf = OwnedBytes.init(p.alloc);
                buf.appendSlice(p.pool.identText(p.source, id)) catch return ParseError.OutOfMemory;
                let bdepth: i32 = 0;
                while (!p.isAtEnd()) {
                    if (p.check(TokenKind.RBracket) and bdepth == 0) break;
                    const t = p.bump()?;
                    if (t.kind == TokenKind.LBracket) bdepth += 1;
                    else if (t.kind == TokenKind.RBracket) bdepth -= 1;
                    buf.appendByte(' ') catch return ParseError.OutOfMemory;
                    buf.appendSlice(t.span.slice(p.source)) catch return ParseError.OutOfMemory;
                }
                sz = ArraySize{ Expr: p.internSlice(buf.asSlice())? };
            }
        } else {
            let buf = OwnedBytes.init(p.alloc);
            let bdepth: i32 = 0;
            while (!p.isAtEnd()) {
                if (p.check(TokenKind.RBracket) and bdepth == 0) break;
                const t = p.bump()?;
                if (t.kind == TokenKind.LBracket) bdepth += 1;
                else if (t.kind == TokenKind.RBracket) bdepth -= 1;
                buf.appendSlice(t.span.slice(p.source)) catch return ParseError.OutOfMemory;
            }
            sz = ArraySize{ Expr: p.internSlice(buf.asSlice())? };
        }
        * = p.expect(TokenKind.RBracket)?;
        const ty = pushTy(p, TypeNode{ FixedArray: FixedArrayType{ elem: first, size: sz } })?;
        return parsePostfixTypeModifiers(p, ty);
    }

    let elements = ManagedVec<u32>.init(p.alloc);
    elements.push(first) catch return ParseError.OutOfMemory;
    if (p.check(TokenKind.Comma)) {
        * = p.bump()?;
        while (!p.check(TokenKind.RBracket) and !p.isAtEnd()) {
            const elem = parseType(p)?;
            elements.push(elem) catch return ParseError.OutOfMemory;
            if (p.check(TokenKind.Comma)) {
                * = p.bump()?;
            }
        }
    }
    * = p.expect(TokenKind.RBracket)?;
    const range = p.pool.pushIdList(elements.asSlice()) catch return ParseError.OutOfMemory;
    const ty = pushTy(p, TypeNode{ Tuple: range })?;
    return parsePostfixTypeModifiers(p, ty);
}

fn parseObjectType(p: *Parser): ParseError!TypeId {
    * = p.bump()?; // '{'
    let field_ids = ManagedVec<u32>.init(p.alloc);
    while (!p.check(TokenKind.RBrace) and !p.isAtEnd()) {
        const f_ident = p.parseIdent()?;
        * = p.expect(TokenKind.Colon)?;
        const ty = parseType(p)?;
        let meta_ids = ManagedVec<u32>.init(p.alloc);
        if (p.check(TokenKind.Ident) and std.mem.eql(u8, p.tokenText(p.peek()), "align") and p.checkAt(1, TokenKind.LParen)) {
            const align_ident = p.parseIdent()?;
            * = p.expect(TokenKind.LParen)?;
            const align_expr = parseExpr(p)?;
            const end_span = p.expect(TokenKind.RParen)?;
            const marg = p.pool.pushMetaArg(MetaArg{ Positional: align_expr }) catch return ParseError.OutOfMemory;
            const args_arr: [1]u32 = [marg];
            const args_range = p.pool.pushIdList(args_arr[0..1]) catch return ParseError.OutOfMemory;
            const mi = p.pool.pushMetaItem(MetaItem{
                span: Span.new(align_ident.span.start, end_span.end),
                name: align_ident,
                args: args_range,
            }) catch return ParseError.OutOfMemory;
            meta_ids.push(mi) catch return ParseError.OutOfMemory;
        }
        const meta_range = p.pool.pushIdList(meta_ids.asSlice()) catch return ParseError.OutOfMemory;
        const fid = p.pool.pushField(Field{
            span: f_ident.span,
            ident: f_ident,
            ty: ty,
            meta: meta_range,
            default_expr: NO_NODE,
            is_pub: true,
            is_static: false,
        }) catch return ParseError.OutOfMemory;
        field_ids.push(fid) catch return ParseError.OutOfMemory;
        if (p.check(TokenKind.Comma)) {
            * = p.bump()?;
        }
    }
    * = p.expect(TokenKind.RBrace)?;
    const range = p.pool.pushIdList(field_ids.asSlice()) catch return ParseError.OutOfMemory;
    return pushTy(p, TypeNode{ Object: range });
}

fn parseNamedType(p: *Parser, tok: Token): ParseError!TypeId {
    const span = tok.span;
    const sym_txt = p.tokenText(tok);
    if (std.mem.eql(u8, sym_txt, "cstr")) return pushTy(p, TypeNode.CStr);
    if (std.mem.eql(u8, sym_txt, "pid")) return pushTy(p, TypeNode.PID);
    if (std.mem.eql(u8, sym_txt, "auto")) return pushTy(p, TypeNode.Auto);

    if (std.mem.eql(u8, sym_txt, "Shared") and p.check(TokenKind.Less)) {
        * = p.bump()?;
        const inner = parseType(p)?;
        * = p.expect(TokenKind.Greater)?;
        return pushTy(p, TypeNode{ Shared: inner });
    }
    if ((std.mem.eql(u8, sym_txt, "Mutex") or
        std.mem.eql(u8, sym_txt, "RwLock") or
        std.mem.eql(u8, sym_txt, "Atomic") or
        std.mem.eql(u8, sym_txt, "LockGuard") or
        std.mem.eql(u8, sym_txt, "ReadGuard") or
        std.mem.eql(u8, sym_txt, "WriteGuard")) and p.check(TokenKind.Less))
    {
        * = p.bump()?;
        const inner = parseType(p)?;
        * = p.expect(TokenKind.Greater)?;
        let buf = OwnedBytes.init(p.alloc);
        buf.appendSlice(sym_txt) catch return ParseError.OutOfMemory;
        buf.appendByte('<') catch return ParseError.OutOfMemory;
        typeToStr(p, inner, &buf)?;
        buf.appendByte('>') catch return ParseError.OutOfMemory;
        const sref = p.internSlice(buf.asSlice())?;
        return pushTy(p, TypeNode{ Ref: Ident.new(span, sref) });
    }
    if (std.mem.eql(u8, sym_txt, "Box") and p.check(TokenKind.Less) and (p.checkAt(1, TokenKind.Dyn) or p.checkAt(1, TokenKind.Ident))) {
        * = p.bump()?;
        let had_dyn = false;
        if (p.check(TokenKind.Dyn)) {
            * = p.bump()?;
            had_dyn = true;
        }
        const tr = p.parseIdent()?;
        if (had_dyn or p.check(TokenKind.Greater)) {
            * = p.expect(TokenKind.Greater)?;
            return pushTy(p, TypeNode{ BoxDyn: tr });
        }
        let full = OwnedBytes.init(p.alloc);
        full.appendSlice("Box<") catch return ParseError.OutOfMemory;
        full.appendSlice(p.pool.identText(p.source, tr)) catch return ParseError.OutOfMemory;
        let angle_depth: i32 = 1;
        let prev_end = tr.span.end;
        while (angle_depth > 0 and !p.isAtEnd()) {
            const t = p.bump()?;
            if (t.kind == TokenKind.Less) angle_depth += 1;
            else if (t.kind == TokenKind.Greater) angle_depth -= 1;
            if (angle_depth == 0) {
                full.appendByte('>') catch return ParseError.OutOfMemory;
                break;
            }
            if (t.span.start > prev_end) {
                full.appendByte(' ') catch return ParseError.OutOfMemory;
            }
            full.appendSlice(t.span.slice(p.source)) catch return ParseError.OutOfMemory;
            prev_end = t.span.end;
        }
        const sref = p.internSlice(full.asSlice())?;
        return pushTy(p, TypeNode{ Ref: Ident.new(span, sref) });
    }
    if ((std.mem.eql(u8, sym_txt, "Map") or std.mem.eql(u8, sym_txt, "Dict") or std.mem.eql(u8, sym_txt, "HashMap") or std.mem.eql(u8, sym_txt, "BTreeMap")) and p.check(TokenKind.Less)) {
        * = p.bump()?;
        const k = parseType(p)?;
        * = p.expect(TokenKind.Comma)?;
        const v = parseType(p)?;
        * = p.expect(TokenKind.Greater)?;
        if (std.mem.eql(u8, sym_txt, "Dict")) {
            return pushTy(p, TypeNode{ Dict: TypePair{ key: k, val: v } });
        }
        return pushTy(p, TypeNode{ Map: TypePair{ key: k, val: v } });
    }
    if ((std.mem.eql(u8, sym_txt, "Set") or std.mem.eql(u8, sym_txt, "HashSet") or std.mem.eql(u8, sym_txt, "BTreeSet")) and p.check(TokenKind.Less)) {
        * = p.bump()?;
        const elem = parseType(p)?;
        * = p.expect(TokenKind.Greater)?;
        return pushTy(p, TypeNode{ Set: elem });
    }
    if ((std.mem.eql(u8, sym_txt, "Array") or std.mem.eql(u8, sym_txt, "Vec")) and p.check(TokenKind.Less)) {
        * = p.bump()?;
        const elem = parseType(p)?;
        * = p.expect(TokenKind.Greater)?;
        return pushTy(p, TypeNode{ Array: elem });
    }

    if (p.check(TokenKind.Dot) or p.check(TokenKind.LParen) or p.check(TokenKind.Less)) {
        let buf = OwnedBytes.init(p.alloc);
        buf.appendSlice(sym_txt) catch return ParseError.OutOfMemory;
        appendTypeChainSuffix(p, &buf)?;
        const sref = p.internSlice(buf.asSlice())?;
        return pushTy(p, TypeNode{ Ref: Ident.new(span, sref) });
    }
    const sref = p.internToken(tok)?;
    return pushTy(p, TypeNode{ Ref: Ident.new(span, sref) });
}

fn parseBaseType(p: *Parser): ParseError!TypeId {
    const saved_rec = p.enterType()?;
    defer { p.leaveType(saved_rec); }
    return parseBaseTypeInner(p);
}

fn parseBaseTypeInner(p: *Parser): ParseError!TypeId {
    const k = p.peekKind();
    const is_inline_kw = (k == TokenKind.Switch or k == TokenKind.Struct or k == TokenKind.Union or k == TokenKind.Enum);
    const is_packed_or_extern = (k == TokenKind.Ident and
        (std.mem.eql(u8, p.tokenText(p.peek()), "packed") or std.mem.eql(u8, p.tokenText(p.peek()), "extern")) and
        (p.checkAt(1, TokenKind.Struct) or p.checkAt(1, TokenKind.Union) or p.checkAt(1, TokenKind.Enum)));
    if (is_inline_kw or is_packed_or_extern) {
        const ty = parseInlineContainerRaw(p)?;
        return parsePostfixTypeModifiers(p, ty);
    }

    // Prefix ?T (abolished -> E0115 with suggestion)
    if (k == TokenKind.Question) {
        const q_tok = p.bump()?;
        const inner = parseBaseType(p)?;
        let inner_buf = OwnedBytes.init(p.alloc);
        typeToStr(p, inner, &inner_buf)?;
        const inner_str = inner_buf.asSlice();
        let sugg_ty = OwnedBytes.init(p.alloc);
        const needs_paren = (inner_str.len > 0 and (inner_str[0] == '[' or inner_str[0] == '*')) or (std.mem.indexOfScalar(u8, inner_str, ' ') != null);
        if (needs_paren) {
            sugg_ty.appendByte('(') catch return ParseError.OutOfMemory;
            sugg_ty.appendSlice(inner_str) catch return ParseError.OutOfMemory;
            sugg_ty.appendSlice(")?") catch return ParseError.OutOfMemory;
        } else {
            sugg_ty.appendSlice(inner_str) catch return ParseError.OutOfMemory;
            sugg_ty.appendByte('?') catch return ParseError.OutOfMemory;
        }
        let sugg = OwnedBytes.init(p.alloc);
        sugg.appendSlice("replace '?") catch return ParseError.OutOfMemory;
        sugg.appendSlice(inner_str) catch return ParseError.OutOfMemory;
        sugg.appendSlice("' with '") catch return ParseError.OutOfMemory;
        sugg.appendSlice(sugg_ty.asSlice()) catch return ParseError.OutOfMemory;
        sugg.appendByte('\'') catch return ParseError.OutOfMemory;
        const end_pos = if (p.prev_token_end > q_tok.span.end) p.prev_token_end else q_tok.span.end;
        p.pushDiag(
            "E0115",
            "prefix optional type '?T' is abolished in CP",
            Span.new(q_tok.span.start, end_pos),
            "Zig-style prefix '?T' is abolished in CP to unify with postfix optional 'T?'.",
            "in CP, optional types place '?' at the end of the type (wrap slice/pointer types in parentheses, e.g. '([]const u8)?').",
            sugg.asSlice(),
        )?;
        const opt_ty = pushTy(p, TypeNode{ Optional: inner })?;
        return parsePostfixTypeModifiers(p, opt_ty);
    }

    if (k == TokenKind.Const) {
        * = p.bump()?;
        const inner_is_paren = p.check(TokenKind.LParen);
        let inner = parseBaseType(p)?;
        let has_unparen_opt = false;
        if (!inner_is_paren and isTypeOptional(p, inner)) {
            inner = unwrapOptionalType(p, inner);
            has_unparen_opt = true;
        }
        const inner_node = p.pool.getType(inner);
        let ty: TypeId = NO_NODE;
        switch (inner_node) {
            .RawPtr rp => {
                const pi_node = p.pool.getType(rp.inner);
                const already_const = switch (pi_node) {
                    .BorrowType b => !b.is_mut and (b.inner == NO_NODE or p.pool.getType(b.inner) != .Array),
                    .Aligned al => std.mem.indexOf(u8, p.pool.strSlice(p.source, al.qual), "const") != null,
                    else => false,
                };
                let const_inner = rp.inner;
                if (!already_const) {
                    const needs_aligned_const = rp.inner != NO_NODE and switch (pi_node) {
                        .Array, .BorrowType => true,
                        else => false,
                    };
                    if (needs_aligned_const) {
                        const qref = p.internSlice("const ")?;
                        const_inner = pushTy(p, TypeNode{
                            Aligned: AlignedType{ qual: qref, inner: rp.inner },
                        })?;
                    } else {
                        const_inner = pushTy(p, TypeNode{
                            BorrowType: BorrowTypeNode{ inner: rp.inner, is_mut: false, lifetimes: IdRange.empty() },
                        })?;
                    }
                }
                ty = pushTy(p, TypeNode{ RawPtr: RawPtrType{ inner: const_inner, depth: rp.depth } })?;
            },
            .BorrowType bt => {
                ty = pushTy(p, TypeNode{
                    BorrowType: BorrowTypeNode{ inner: bt.inner, is_mut: false, lifetimes: bt.lifetimes },
                })?;
            },
            else => {
                ty = pushTy(p, TypeNode{
                    BorrowType: BorrowTypeNode{ inner: inner, is_mut: false, lifetimes: IdRange.empty() },
                })?;
            },
        }
        if (has_unparen_opt) {
            ty = pushTy(p, TypeNode{ Optional: ty })?;
        }
        return parsePostfixTypeModifiers(p, ty);
    }

    if (k == TokenKind.Dyn) {
        * = p.bump()?;
        const tr = p.parseIdent()?;
        return pushTy(p, TypeNode{ BareDyn: tr });
    }

    if (k == TokenKind.Fn) {
        const ty = parseFnTypeSig(p, false)?;
        return parsePostfixTypeModifiers(p, ty);
    }

    if (k == TokenKind.At) {
        if (p.checkAt(1, TokenKind.Ident) and std.mem.eql(u8, p.tokenText(p.peekAt(1)), "c")) {
            if (p.checkAt(2, TokenKind.Fn)) {
                * = p.bump()?; // '@'
                * = p.bump()?; // 'c'
                const ty = parseFnTypeSig(p, true)?;
                return parsePostfixTypeModifiers(p, ty);
            }
            if (p.checkAt(2, TokenKind.LParen)) {
                if (p.checkAt(3, TokenKind.LParen)) {
                    * = p.bump()?; // '@'
                    * = p.bump()?; // 'c'
                    * = p.bump()?; // outer '('
                    const ty = parseFnTypeSigBody(p, true)?;
                    * = p.expect(TokenKind.RParen)?;
                    return parsePostfixTypeModifiers(p, ty);
                }
                const snap = p.save();
                p.suppress_errors = true;
                * = p.bump() catch { p.restore(snap); return ParseError.SyntaxError; };
                * = p.bump() catch { p.restore(snap); return ParseError.SyntaxError; };
                * = p.bump() catch { p.restore(snap); return ParseError.SyntaxError; };
                let depth: i32 = 1;
                while (depth > 0 and !p.isAtEnd()) {
                    const t = p.bump() catch break;
                    if (t.kind == TokenKind.LParen) depth += 1;
                    else if (t.kind == TokenKind.RParen) depth -= 1;
                }
                const is_c_fn = p.check(TokenKind.Colon) or p.check(TokenKind.Arrow);
                p.restore(snap);
                if (is_c_fn) {
                    * = p.bump()?; // '@'
                    * = p.bump()?; // 'c'
                    const ty = parseFnTypeSigBody(p, true)?;
                    return parsePostfixTypeModifiers(p, ty);
                }
            }
        }
        * = p.bump()?; // '@'
        const id = p.parseIdent()?;
        let buf = OwnedBytes.init(p.alloc);
        buf.appendByte('@') catch return ParseError.OutOfMemory;
        buf.appendSlice(p.pool.identText(p.source, id)) catch return ParseError.OutOfMemory;
        if (p.check(TokenKind.LParen)) {
            appendBalancedDelim(p, TokenKind.LParen, TokenKind.RParen, '(', ')', &buf)?;
        }
        while (p.check(TokenKind.Dot)) {
            * = p.bump()?;
            const next = p.parseIdent()?;
            buf.appendByte('.') catch return ParseError.OutOfMemory;
            buf.appendSlice(p.pool.identText(p.source, next)) catch return ParseError.OutOfMemory;
        }
        const sref = p.internSlice(buf.asSlice())?;
        const ty = pushTy(p, TypeNode{ Ref: Ident.new(id.span, sref) })?;
        return parsePostfixTypeModifiers(p, ty);
    }

    if (k == TokenKind.LParen) {
        const is_fn_ptr = p.checkAt(1, TokenKind.Fn) or
            (p.checkAt(1, TokenKind.At) and p.checkAt(2, TokenKind.Ident) and std.mem.eql(u8, p.tokenText(p.peekAt(2)), "c") and p.checkAt(3, TokenKind.Fn));
        if (is_fn_ptr) {
            * = p.bump()?; // '('
            let is_c = false;
            if (p.check(TokenKind.At)) {
                * = p.bump()?; // '@'
                * = p.bump()?; // 'c'
                is_c = true;
            }
            const ty = parseFnTypeSig(p, is_c)?;
            * = p.expect(TokenKind.RParen)?;
            return parsePostfixTypeModifiers(p, ty);
        }
        * = p.bump()?; // '('
        if (p.check(TokenKind.RParen)) {
            * = p.bump()?;
            const empty_tup = pushTy(p, TypeNode{ Tuple: IdRange.empty() })?;
            return parsePostfixTypeModifiers(p, empty_tup);
        }
        const first = parseType(p)?;
        if (p.check(TokenKind.Comma)) {
            let elems = ManagedVec<u32>.init(p.alloc);
            elems.push(first) catch return ParseError.OutOfMemory;
            * = p.bump()?;
            while (!p.check(TokenKind.RParen) and !p.isAtEnd()) {
                const elem = parseType(p)?;
                elems.push(elem) catch return ParseError.OutOfMemory;
                if (p.check(TokenKind.Comma)) {
                    * = p.bump()?;
                }
            }
            * = p.expect(TokenKind.RParen)?;
            const range = p.pool.pushIdList(elems.asSlice()) catch return ParseError.OutOfMemory;
            const tup = pushTy(p, TypeNode{ Tuple: range })?;
            return parsePostfixTypeModifiers(p, tup);
        }
        * = p.expect(TokenKind.RParen)?;
        return parsePostfixTypeModifiers(p, first);
    }

    if (k == TokenKind.Star) return parseStarType(p);
    if (k == TokenKind.Ampersand) return parseAmpersandType(p);
    if (k == TokenKind.LBracket) return parseBracketType(p);
    if (k == TokenKind.LBrace) return parseObjectType(p);

    let is_legacy_error_union = false;
    if (p.check(TokenKind.Bang)) {
        * = p.bump()?;
        is_legacy_error_union = true;
    }

    if (p.isAtEnd()) {
        p.emitEndOfInput()?;
        return ParseError.EndOfInput;
    }
    const tok = p.bump()?;
    const span = tok.span;
    let ty: TypeId = NO_NODE;
    if (tok.kind == TokenKind.U8) ty = pushTy(p, TypeNode.U8)?;
    else if (tok.kind == TokenKind.I8) ty = pushTy(p, TypeNode.I8)?;
    else if (tok.kind == TokenKind.U16) ty = pushTy(p, TypeNode.U16)?;
    else if (tok.kind == TokenKind.I16) ty = pushTy(p, TypeNode.I16)?;
    else if (tok.kind == TokenKind.I32) ty = pushTy(p, TypeNode.I32)?;
    else if (tok.kind == TokenKind.U32) ty = pushTy(p, TypeNode.U32)?;
    else if (tok.kind == TokenKind.I64) ty = pushTy(p, TypeNode.I64)?;
    else if (tok.kind == TokenKind.U64) ty = pushTy(p, TypeNode.U64)?;
    else if (tok.kind == TokenKind.I128) ty = pushTy(p, TypeNode.I128)?;
    else if (tok.kind == TokenKind.U128) ty = pushTy(p, TypeNode.U128)?;
    else if (tok.kind == TokenKind.ISize) ty = pushTy(p, TypeNode.ISize)?;
    else if (tok.kind == TokenKind.USize) ty = pushTy(p, TypeNode.USize)?;
    else if (tok.kind == TokenKind.F32) ty = pushTy(p, TypeNode.F32)?;
    else if (tok.kind == TokenKind.F64) ty = pushTy(p, TypeNode.F64)?;
    else if (tok.kind == TokenKind.String) ty = pushTy(p, TypeNode.String)?;
    else if (tok.kind == TokenKind.Void) ty = pushTy(p, TypeNode.Void)?;
    else if (tok.kind == TokenKind.Bool) ty = pushTy(p, TypeNode.Bool)?;
    else if (tok.kind == TokenKind.CStr) ty = pushTy(p, TypeNode.CStr)?;
    else if (tok.kind == TokenKind.Auto) ty = pushTy(p, TypeNode.Auto)?;
    else if (tok.kind == TokenKind.Any) {
        p.pushDiag(
            "E0119",
            "'any' type is abolished in CP",
            span,
            "CP is a strongly typed language and does not support dynamic 'any' types.",
            "use a concrete type, 'auto' for compile-time generic deduction, or a tagged union / trait.",
            "replace 'any' with 'auto' or a concrete type",
        )?;
        ty = pushTy(p, TypeNode.Auto)?;
    } else if (tok.kind == TokenKind.ErrorKw) {
        const sref = p.internSlice("Error")?;
        ty = pushTy(p, TypeNode{ Ref: Ident.new(span, sref) })?;
    } else if (tok.kind == TokenKind.TypeKw) {
        const sref = p.internSlice("type")?;
        ty = pushTy(p, TypeNode{ Ref: Ident.new(span, sref) })?;
    } else if (tok.kind == TokenKind.Meta) {
        let buf = OwnedBytes.init(p.alloc);
        buf.appendSlice("meta") catch return ParseError.OutOfMemory;
        appendTypeChainSuffix(p, &buf)?;
        const sref = p.internSlice(buf.asSlice())?;
        ty = pushTy(p, TypeNode{ Ref: Ident.new(span, sref) })?;
    } else if (tok.kind == TokenKind.Ident) {
        ty = parseNamedType(p, tok)?;
    } else {
        p.emitUnexpected(tok.kind, span)?;
        return ParseError.SyntaxError;
    }

    ty = parsePostfixTypeModifiers(p, ty)?;
    if (is_legacy_error_union) {
        ty = pushTy(p, TypeNode{ ErrorUnion: ty })?;
    }
    return ty;
}

pub fn parseTypePrimary(p: *Parser): ParseError!TypeId {
    return parseBaseType(p);
}

pub fn parseType(p: *Parser): ParseError!TypeId {
    const saved_rec = p.enterType()?;
    defer { p.leaveType(saved_rec); }
    return parseTypeInner(p);
}

fn parseTypeInner(p: *Parser): ParseError!TypeId {
    if (p.check(TokenKind.If)) {
        * = p.bump()?;
        * = p.expect(TokenKind.LParen)?;
        const cond = parseExpr(p)?;
        * = p.expect(TokenKind.RParen)?;
        const then_ty = parseType(p)?;
        * = p.expect(TokenKind.Else)?;
        const else_ty = parseType(p)?;
        return pushTy(p, TypeNode{
            Conditional: ConditionalType{ cond: cond, then_ty: then_ty, else_ty: else_ty },
        });
    }
    if (p.check(TokenKind.At)) {
        const nk = p.peekKindAt(1);
        const is_at_if = (nk == TokenKind.If) or (nk == TokenKind.Ident and std.mem.eql(u8, p.tokenText(p.peekAt(1)), "if"));
        if (is_at_if) {
            * = p.bump()?; // '@'
            * = p.bump()?; // 'if'
            * = p.expect(TokenKind.LParen)?;
            const cond = parseExpr(p)?;
            * = p.expect(TokenKind.RParen)?;
            const then_ty = parseType(p)?;
            * = p.expect(TokenKind.Else)?;
            const else_ty = parseType(p)?;
            return pushTy(p, TypeNode{
                Conditional: ConditionalType{ cond: cond, then_ty: then_ty, else_ty: else_ty },
            });
        }
    }
    if (p.check(TokenKind.Bang)) {
        * = p.bump()?;
        if (p.check(TokenKind.LParen) and isErrorTypeRhsStart(p)) {
            const err = parseErrorTypeRhs(p)?;
            const nk = p.peekKind();
            const stop_after = (nk == TokenKind.LBrace or nk == TokenKind.Semicolon or nk == TokenKind.Comma or nk == TokenKind.RParen);
            const ok_ty = if (isTypeStart(nk) and !stop_after) parseType(p)? else pushTy(p, TypeNode.Void)?;
            return pushTy(p, TypeNode{ ResultType: ResultTypeNode{ ok_ty: ok_ty, err_ty: err } });
        }
        const nk = p.peekKind();
        const is_bare_bang = match (nk) {
            TokenKind.LBrace, TokenKind.Semicolon, TokenKind.Comma,
            TokenKind.RParen, TokenKind.RBracket, TokenKind.Assign, TokenKind.Eof => true,
            else => false,
        };
        if (is_bare_bang) {
            const v = pushTy(p, TypeNode.Void)?;
            return pushTy(p, TypeNode{ ErrorUnion: v });
        }
        const inner = parseType(p)?;
        return pushTy(p, TypeNode{ ErrorUnion: inner });
    }

    const base = parseBaseTypeInner(p)?;
    if (p.check(TokenKind.Bang)) {
        * = p.bump()?;
        const base_node = p.pool.getType(base);
        switch (base_node) {
            .Ref id => {
                const sym = p.pool.identText(p.source, id);
                if (std.mem.eql(u8, sym, "anyerror") or std.mem.eql(u8, sym, "AnyErr")) {
                    const ok_ty = parseType(p)?;
                    return pushTy(p, TypeNode{ ResultType: ResultTypeNode{ ok_ty: ok_ty, err_ty: ErrorType.AnyErr } });
                }
                const rhs_k = p.peekKind();
                const rhs_is_non_error = match (rhs_k) {
                    TokenKind.Void, TokenKind.Bool, TokenKind.U8, TokenKind.I8,
                    TokenKind.U16, TokenKind.I16, TokenKind.U32, TokenKind.I32,
                    TokenKind.U64, TokenKind.I64, TokenKind.U128, TokenKind.I128,
                    TokenKind.USize, TokenKind.ISize, TokenKind.F32, TokenKind.F64,
                    TokenKind.String, TokenKind.CStr, TokenKind.Star, TokenKind.Question,
                    TokenKind.LBracket => true,
                    else => false,
                };
                if (std.mem.endsWith(u8, sym, "Error") or
                    std.mem.endsWith(u8, sym, "Err") or
                    std.mem.endsWith(u8, sym, "OOM") or
                    std.mem.startsWith(u8, sym, "error{") or
                    rhs_is_non_error)
                {
                    const ok_ty = parseType(p)?;
                    return pushTy(p, TypeNode{ ResultType: ResultTypeNode{ ok_ty: ok_ty, err_ty: ErrorType{ Named: id } } });
                }
            },
            else => {},
        }
        if (isErrorTypeRhsStart(p)) {
            const err = parseErrorTypeRhs(p)?;
            return pushTy(p, TypeNode{ ResultType: ResultTypeNode{ ok_ty: base, err_ty: err } });
        }
        return pushTy(p, TypeNode{ ErrorUnion: base });
    }
    return base;
}

/// Parses `<T: Bound1 + Bound2, const N: usize>` generic parameter list.
/// Source parity: cpc/src/parser/decl.rs::parse_generic_params.
pub fn parseGenericParams(p: *Parser): ParseError!IdRange {
    if (!p.check(TokenKind.Less)) {
        return IdRange.empty();
    }
    * = p.bump()?; // '<'
    let param_ids = ManagedVec<u32>.init(p.alloc);
    while (!p.check(TokenKind.Greater) and !p.isAtEnd()) {
        if (p.check(TokenKind.Const)) {
            * = p.bump()?;
            const p_ident = p.parseIdent()?;
            * = p.expect(TokenKind.Colon)?;
            const ty = parseType(p)?;
            const gid = p.pool.pushGenericParam(GenericParam{
                Const: GenericConstParam{ ident: p_ident, ty: ty },
            }) catch return ParseError.OutOfMemory;
            param_ids.push(gid) catch return ParseError.OutOfMemory;
        } else {
            const p_ident = p.parseIdent()?;
            let bound_ids = ManagedVec<u32>.init(p.alloc);
            if (p.check(TokenKind.Colon)) {
                * = p.bump()?;
                while (true) {
                    const bound_ident = p.parseIdent()?;
                    const bid = p.pool.pushIdent(bound_ident) catch return ParseError.OutOfMemory;
                    bound_ids.push(bid) catch return ParseError.OutOfMemory;
                    if (p.check(TokenKind.Plus)) {
                        * = p.bump()?;
                    } else {
                        break;
                    }
                }
            }
            const bounds_range = p.pool.pushIdList(bound_ids.asSlice()) catch return ParseError.OutOfMemory;
            const gid = p.pool.pushGenericParam(GenericParam{
                Type: GenericTypeParam{ ident: p_ident, bounds: bounds_range },
            }) catch return ParseError.OutOfMemory;
            param_ids.push(gid) catch return ParseError.OutOfMemory;
        }
        if (p.check(TokenKind.Comma)) {
            * = p.bump()?;
        }
    }
    * = p.expect(TokenKind.Greater)?;
    return p.pool.pushIdList(param_ids.asSlice()) catch return ParseError.OutOfMemory;
}

/// Parses `<Type1, Type2, ...>` generic type argument list and returns IdRange of TypeId.
pub fn parseGenericArgs(p: *Parser): ParseError!IdRange {
    if (!p.check(TokenKind.Less)) {
        return IdRange.empty();
    }
    * = p.bump()?; // '<'
    let arg_ids = ManagedVec<u32>.init(p.alloc);
    while (!p.check(TokenKind.Greater) and !p.isAtEnd()) {
        const ty = parseType(p)?;
        arg_ids.push(ty) catch return ParseError.OutOfMemory;
        if (p.check(TokenKind.Comma)) {
            * = p.bump()?;
        } else {
            break;
        }
    }
    * = p.expect(TokenKind.Greater)?;
    return p.pool.pushIdList(arg_ids.asSlice()) catch return ParseError.OutOfMemory;
}

/// Speculatively checks if the current `<...>` token sequence is a generic type argument list
/// followed by `(`, `.`, or `{`. Uses `p.save()`/`p.restore()` and NEVER mutates `p.diags`.
pub fn isGenericCallAhead(p: *Parser): bool {
    if (!p.check(TokenKind.Less)) return false;
    const snap = p.save();
    p.suppress_errors = true;
    * = p.bump() catch {
        p.restore(snap);
        return false;
    };
    let count: usize = 0;
    let closed = false;
    while (!p.isAtEnd()) {
        if (p.check(TokenKind.Greater)) {
            * = p.bump() catch {
                p.restore(snap);
                return false;
            };
            closed = true;
            break;
        }
        if (p.check(TokenKind.IntLiteral)) {
            * = p.bump() catch {
                p.restore(snap);
                return false;
            };
        } else {
            * = parseType(p) catch {
                p.restore(snap);
                return false;
            };
        }
        count += 1;
        if (p.check(TokenKind.Comma)) {
            * = p.bump() catch {
                p.restore(snap);
                return false;
            };
        } else if (p.check(TokenKind.Greater)) {
            * = p.bump() catch {
                p.restore(snap);
                return false;
            };
            closed = true;
            break;
        } else {
            p.restore(snap);
            return false;
        }
    }
    let result = false;
    if (closed and count > 0) {
        const nk = p.peekKind();
        if (nk == TokenKind.LParen or nk == TokenKind.Dot or nk == TokenKind.LBrace) {
            result = true;
        }
    }
    p.restore(snap);
    return result;
}
