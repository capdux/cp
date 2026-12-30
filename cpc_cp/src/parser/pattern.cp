// cpc_cp/src/parser/pattern.cp
// Complete 1:1 lossless CP pattern parser matching cpc/src/parser/pattern.rs.
// Exports: parsePattern.
// Uses p.save()/p.restore() for all speculative lookaheads (NEVER mutates p.diags).

import std from "std";
import { OwnedBytes, ManagedVec } from "cap:col";
import { Span, NO_NODE } from "../span.cp";
import { Token, TokenKind } from "../token.cp";
import {
    StrRef, IdRange, Ident, PatternId, TypeId,
    RangeBound, RangePattern, BindingPattern, TypeMatchPattern,
    DestructureMode, ObjectPatProp, EnumPattern, Lit, Pattern, TypeNode
} from "../ast.cp";
import { Parser, ParseError } from "./state.cp";
import { parseType, parsePostfixTypeModifiers } from "./types.cp";
import { isUpperStart } from "./types_ext.cp";
import { parseExprMinPrec } from "./expr.cp";

fn pushPat(p: *Parser, node: Pattern): ParseError!PatternId {
    return p.pool.pushPattern(node) catch return ParseError.OutOfMemory;
}

pub fn parsePattern(p: *Parser): ParseError!PatternId {
    if (p.recursion_depth >= 64) {
        p.emitGeneric("maximum pattern nesting depth exceeded", p.peekSpan())?;
        return ParseError.LimitExceeded;
    }
    p.recursion_depth += 1;
    defer { p.recursion_depth -= 1; }
    return parsePatternInner(p);
}

fn parsePatternInner(p: *Parser): ParseError!PatternId {
    const first = parseSinglePattern(p)?;
    if (p.check(TokenKind.Pipe) or (p.in_switch_arm > 0 and p.in_paren_pattern == 0 and p.check(TokenKind.Comma))) {
        let pats = ManagedVec<u32>.init(p.alloc);
        pats.push(first) catch return ParseError.OutOfMemory;
        while (p.check(TokenKind.Pipe) or (p.in_switch_arm > 0 and p.in_paren_pattern == 0 and p.check(TokenKind.Comma))) {
            const sep_is_comma = p.check(TokenKind.Comma);
            * = p.bump()?;
            if (sep_is_comma and p.check(TokenKind.FatArrow)) {
                break;
            }
            const next_p = parseSinglePattern(p)?;
            pats.push(next_p) catch return ParseError.OutOfMemory;
        }
        const range = p.pool.pushIdList(pats.asSlice()) catch return ParseError.OutOfMemory;
        return pushPat(p, Pattern{ Or: range });
    }
    return first;
}

fn tryParseRangeBound(p: *Parser): RangeBound? {
    if (p.isAtEnd()) return null;
    const tok = p.bump() catch return null;
    if (tok.kind == TokenKind.Minus) {
        if (p.isAtEnd()) return null;
        const next_tok = p.bump() catch return null;
        if (next_tok.kind == TokenKind.IntLiteral) {
            return RangeBound{ Int: -next_tok.int_val };
        }
        if (next_tok.kind == TokenKind.Ident) {
            const sym = p.internToken(next_tok) catch return null;
            return RangeBound{
                NegIdent: Ident.new(Span.new(tok.span.start, next_tok.span.end), sym),
            };
        }
        return null;
    }
    if (tok.kind == TokenKind.IntLiteral) {
        return RangeBound{ Int: tok.int_val };
    }
    if (tok.kind == TokenKind.Ident) {
        const sym = p.internToken(tok) catch return null;
        return RangeBound{ Ident: Ident.new(tok.span, sym) };
    }
    return null;
}

fn isSwitchArmTypeKeyword(kind: TokenKind): bool {
    return match (kind) {
        TokenKind.U8, TokenKind.I8, TokenKind.U16, TokenKind.I16,
        TokenKind.U32, TokenKind.I32, TokenKind.U64, TokenKind.I64,
        TokenKind.U128, TokenKind.I128, TokenKind.USize, TokenKind.ISize,
        TokenKind.F32, TokenKind.F64, TokenKind.Bool, TokenKind.Void,
        TokenKind.TypeKw, TokenKind.String, TokenKind.CStr,
        TokenKind.Any, TokenKind.Auto => true,
        else => false,
    };
}

fn isSwitchArmTypeFollower(kind: TokenKind): bool {
    return match (kind) {
        TokenKind.FatArrow, TokenKind.Comma, TokenKind.Pipe, TokenKind.If => true,
        else => false,
    };
}

fn parseEnumFieldsBrace(p: *Parser): ParseError!IdRange {
    * = p.bump()?; // '{'
    p.in_paren_pattern += 1;
    defer { p.in_paren_pattern -= 1; }
    let props = ManagedVec<u32>.init(p.alloc);
    while (!p.check(TokenKind.RBrace) and !p.isAtEnd()) {
        if (p.check(TokenKind.DotDotDot)) {
            const dot_tok = p.bump()?;
            let key = Ident.new(dot_tok.span, p.internSlice("_")?);
            if (!p.check(TokenKind.Comma) and !p.check(TokenKind.RBrace) and !p.isAtEnd()) {
                key = p.parseIdent()?;
            }
            const pid = p.pool.pushObjectPatProp(ObjectPatProp{
                key: key,
                val: NO_NODE,
                is_rest: true,
                mode: DestructureMode.ReadOnly,
            }) catch return ParseError.OutOfMemory;
            props.push(pid) catch return ParseError.OutOfMemory;
            if (p.check(TokenKind.Comma)) {
                * = p.bump()?;
            }
            continue;
        }
        const key = p.parseIdent()?;
        let val: PatternId = NO_NODE;
        if (p.check(TokenKind.Colon)) {
            * = p.bump()?;
            val = parsePattern(p)?;
        }
        const pid = p.pool.pushObjectPatProp(ObjectPatProp{
            key: key,
            val: val,
            is_rest: false,
            mode: DestructureMode.ReadOnly,
        }) catch return ParseError.OutOfMemory;
        props.push(pid) catch return ParseError.OutOfMemory;
        if (p.check(TokenKind.Comma)) {
            * = p.bump()?;
        }
    }
    * = p.expect(TokenKind.RBrace)?;
    return p.pool.pushIdList(props.asSlice()) catch return ParseError.OutOfMemory;
}

fn parseEnumPayloadSuffix(p: *Parser, span: Span, enum_name: Ident, variant_name: Ident): ParseError!PatternId {
    let fields: IdRange? = null;
    let tuple_pats: IdRange? = null;
    if (p.check(TokenKind.LParen)) {
        * = p.bump()?;
        p.in_paren_pattern += 1;
        defer { p.in_paren_pattern -= 1; }
        let pats = ManagedVec<u32>.init(p.alloc);
        while (!p.check(TokenKind.RParen) and !p.isAtEnd()) {
            const sub = parsePattern(p)?;
            pats.push(sub) catch return ParseError.OutOfMemory;
            if (p.check(TokenKind.Comma)) {
                * = p.bump()?;
            }
        }
        * = p.expect(TokenKind.RParen)?;
        tuple_pats = p.pool.pushIdList(pats.asSlice()) catch return ParseError.OutOfMemory;
    } else if (p.check(TokenKind.LBracket)) {
        * = p.bump()?;
        p.in_paren_pattern += 1;
        defer { p.in_paren_pattern -= 1; }
        let pats = ManagedVec<u32>.init(p.alloc);
        while (!p.check(TokenKind.RBracket) and !p.isAtEnd()) {
            const sub = parsePattern(p)?;
            pats.push(sub) catch return ParseError.OutOfMemory;
            if (p.check(TokenKind.Comma)) {
                * = p.bump()?;
            }
        }
        * = p.expect(TokenKind.RBracket)?;
        tuple_pats = p.pool.pushIdList(pats.asSlice()) catch return ParseError.OutOfMemory;
    } else if (p.check(TokenKind.LBrace)) {
        fields = parseEnumFieldsBrace(p)?;
    } else if (p.check(TokenKind.Ident)) {
        const key = p.parseIdent()?;
        const key_pat = pushPat(p, Pattern{ Ident: key })?;
        const arr: [1]u32 = [key_pat as u32];
        tuple_pats = p.pool.pushIdList(arr[0..1]) catch return ParseError.OutOfMemory;
    }
    const eid = p.pool.pushEnumPattern(EnumPattern{
        span: span,
        enum_name: enum_name,
        variant_name: variant_name,
        fields: fields,
        tuple_pats: tuple_pats,
    }) catch return ParseError.OutOfMemory;
    return pushPat(p, Pattern{ Enum: eid });
}

fn parseObjectPattern(p: *Parser): ParseError!PatternId {
    * = p.bump()?; // '{'
    p.in_paren_pattern += 1;
    defer { p.in_paren_pattern -= 1; }
    let props = ManagedVec<u32>.init(p.alloc);
    while (!p.check(TokenKind.RBrace) and !p.isAtEnd()) {
        if (p.check(TokenKind.DotDotDot)) {
            const dot_tok = p.bump()?;
            let key = Ident.new(dot_tok.span, p.internSlice("*")?);
            let val: PatternId = NO_NODE;
            if (!p.check(TokenKind.Comma) and !p.check(TokenKind.RBrace) and !p.isAtEnd()) {
                if (p.check(TokenKind.Star)) {
                    const st = p.bump()?;
                    key = Ident.new(st.span, p.internSlice("*")?);
                    val = pushPat(p, Pattern.Wildcard)?;
                } else {
                    key = p.parseIdent()?;
                }
            } else {
                val = pushPat(p, Pattern.Wildcard)?;
            }
            const pid = p.pool.pushObjectPatProp(ObjectPatProp{
                key: key,
                val: val,
                is_rest: true,
                mode: DestructureMode.ReadOnly,
            }) catch return ParseError.OutOfMemory;
            props.push(pid) catch return ParseError.OutOfMemory;
            if (p.check(TokenKind.Comma)) {
                * = p.bump()?;
            }
            continue;
        }
        let prop_mode = DestructureMode.ReadOnly;
        if (p.check(TokenKind.Star)) {
            * = p.bump()?;
            prop_mode = DestructureMode.MutBorrow;
        } else if (p.check(TokenKind.Move) or p.check(TokenKind.Own)) {
            * = p.bump()?;
            prop_mode = DestructureMode.Move;
        }
        const key = p.parseIdent()?;
        if (std.mem.eql(u8, p.pool.identText(p.source, key), "mut") and !p.check(TokenKind.Colon) and p.check(TokenKind.Ident)) {
            p.emitUnexpected(TokenKind.Mut, key.span)?;
            return ParseError.SyntaxError;
        }
        let val: PatternId = NO_NODE;
        if (p.check(TokenKind.Colon)) {
            * = p.bump()?;
            val = parsePattern(p)?;
        }
        const pid = p.pool.pushObjectPatProp(ObjectPatProp{
            key: key,
            val: val,
            is_rest: false,
            mode: prop_mode,
        }) catch return ParseError.OutOfMemory;
        props.push(pid) catch return ParseError.OutOfMemory;
        if (p.check(TokenKind.Comma)) {
            * = p.bump()?;
        }
    }
    * = p.expect(TokenKind.RBrace)?;
    const range = p.pool.pushIdList(props.asSlice()) catch return ParseError.OutOfMemory;
    return pushPat(p, Pattern{ Object: range });
}

fn parseSinglePattern(p: *Parser): ParseError!PatternId {
    if (p.in_switch_arm > 0 and p.in_paren_pattern == 0) {
        const k = p.peekKind();
        if (isSwitchArmTypeKeyword(k)) {
            const ty = parseType(p)?;
            return pushPat(p, Pattern{ Type: ty });
        }
        const is_star_wildcard = (k == TokenKind.Star) and (isSwitchArmTypeFollower(p.peekKindAt(1)) or p.peekKindAt(1) == TokenKind.Eof);
        if ((k == TokenKind.Star or k == TokenKind.LBracket or k == TokenKind.Question) and !is_star_wildcard) {
            const snap = p.save();
            p.suppress_errors = true;
            let parsed_ok = false;
            let parsed_ty: TypeId = NO_NODE;
            const ty_res = parseType(p) catch NO_NODE;
            if (ty_res != NO_NODE and isSwitchArmTypeFollower(p.peekKind())) {
                parsed_ok = true;
                parsed_ty = ty_res;
            }
            if (parsed_ok) {
                p.suppress_errors = snap.suppress_errors;
                return pushPat(p, Pattern{ Type: parsed_ty });
            }
            p.restore(snap);
        }
    }

    const k = p.peekKind();
    if (k == TokenKind.At) {
        const expr = parseExprMinPrec(p, 255)?;
        return pushPat(p, Pattern{ Expr: expr });
    }
    if (k == TokenKind.Mut) {
        const tok = p.bump()?;
        p.emitUnexpected(TokenKind.Mut, tok.span)?;
        return ParseError.SyntaxError;
    }
    if (k == TokenKind.Null) {
        * = p.bump()?;
        return pushPat(p, Pattern.Null);
    }
    if (k == TokenKind.DotDotDot) {
        * = p.bump()?;
        const nk = p.peekKind();
        const is_end_delim = match (nk) {
            TokenKind.Comma, TokenKind.RBracket, TokenKind.RBrace,
            TokenKind.RParen, TokenKind.Pipe, TokenKind.FatArrow, TokenKind.Eof => true,
            else => false,
        };
        if (!is_end_delim) {
            const id = p.parseIdent()?;
            const inner = pushPat(p, Pattern{ Ident: id })?;
            return pushPat(p, Pattern{ Rest: inner });
        }
        const wild = pushPat(p, Pattern.Wildcard)?;
        return pushPat(p, Pattern{ Rest: wild });
    }
    if (k == TokenKind.LBracket) {
        * = p.bump()?;
        p.in_paren_pattern += 1;
        defer { p.in_paren_pattern -= 1; }
        let elems = ManagedVec<u32>.init(p.alloc);
        while (!p.check(TokenKind.RBracket) and !p.isAtEnd()) {
            const elem = parsePattern(p)?;
            elems.push(elem) catch return ParseError.OutOfMemory;
            if (p.check(TokenKind.Comma)) {
                * = p.bump()?;
            }
        }
        * = p.expect(TokenKind.RBracket)?;
        const range = p.pool.pushIdList(elems.asSlice()) catch return ParseError.OutOfMemory;
        return pushPat(p, Pattern{ Tuple: range });
    }
    if (k == TokenKind.LParen) {
        * = p.bump()?;
        p.in_paren_pattern += 1;
        defer { p.in_paren_pattern -= 1; }
        if (p.check(TokenKind.RParen)) {
            * = p.bump()?;
            return pushPat(p, Pattern{ Tuple: IdRange.empty() });
        }
        const first = parsePattern(p)?;
        if (p.check(TokenKind.Comma)) {
            let elems = ManagedVec<u32>.init(p.alloc);
            elems.push(first) catch return ParseError.OutOfMemory;
            * = p.bump()?;
            while (!p.check(TokenKind.RParen) and !p.isAtEnd()) {
                const elem = parsePattern(p)?;
                elems.push(elem) catch return ParseError.OutOfMemory;
                if (p.check(TokenKind.Comma)) {
                    * = p.bump()?;
                }
            }
            * = p.expect(TokenKind.RParen)?;
            const range = p.pool.pushIdList(elems.asSlice()) catch return ParseError.OutOfMemory;
            return pushPat(p, Pattern{ Tuple: range });
        }
        * = p.expect(TokenKind.RParen)?;
        return first;
    }
    if (k == TokenKind.LBrace) {
        return parseObjectPattern(p);
    }
    if (k == TokenKind.Dot) {
        * = p.bump()?;
        const variant_name = p.parseMemberIdent()?;
        return parseEnumPayloadSuffix(p, Span.empty(), Ident.empty(), variant_name);
    }
    if (k == TokenKind.Star or k == TokenKind.Bang or k == TokenKind.Else) {
        * = p.bump()?;
        return pushPat(p, Pattern.Wildcard);
    }

    // Speculative range pattern probe: 1..=10, 1..10, 1...10, -A...-1
    {
        const snap = p.save();
        p.suppress_errors = true;
        if (start_bound := tryParseRangeBound(p)) {
            const rk = p.peekKind();
            if (rk == TokenKind.DotDotDot or rk == TokenKind.DotDotEq or rk == TokenKind.DotDot) {
                const op_tok = p.bump() catch {
                    p.restore(snap);
                    return ParseError.SyntaxError;
                };
                const inclusive = (op_tok.kind == TokenKind.DotDotDot or op_tok.kind == TokenKind.DotDotEq);
                if (end_bound := tryParseRangeBound(p)) {
                    p.suppress_errors = snap.suppress_errors;
                    const rid = p.pool.pushRangePattern(RangePattern{
                        start: start_bound,
                        end: end_bound,
                        inclusive: inclusive,
                    }) catch return ParseError.OutOfMemory;
                    return pushPat(p, Pattern{ Range: rid });
                }
            }
        }
        p.restore(snap);
    }

    // Negative integer / float literal
    if (k == TokenKind.Minus) {
        if (p.checkAt(1, TokenKind.IntLiteral)) {
            * = p.bump()?;
            const it = p.bump()?;
            return pushPat(p, Pattern{ Lit: Lit{ Int: -it.int_val } });
        }
        if (p.checkAt(1, TokenKind.FloatLiteral)) {
            * = p.bump()?;
            const ft = p.bump()?;
            return pushPat(p, Pattern{ Lit: Lit{ Float: -ft.float_val } });
        }
    }
    if (k == TokenKind.IntLiteral) {
        const it = p.bump()?;
        return pushPat(p, Pattern{ Lit: Lit{ Int: it.int_val } });
    }
    if (k == TokenKind.FloatLiteral) {
        const ft = p.bump()?;
        return pushPat(p, Pattern{ Lit: Lit{ Float: ft.float_val } });
    }
    if (k == TokenKind.StringLiteral) {
        const st = p.bump()?;
        const sref = p.internToken(st)?;
        return pushPat(p, Pattern{ Lit: Lit{ Str: sref } });
    }

    // Identifier-led patterns
    const first_id = p.parseIdent()?;
    if (p.check(TokenKind.ColonAssign)) {
        * = p.bump()?;
        const subpat = parsePattern(p)?;
        return pushPat(p, Pattern{
            Binding: BindingPattern{ ident: first_id, subpat: subpat },
        });
    }
    if (p.in_switch_arm > 0 and p.check(TokenKind.Colon)) {
        * = p.bump()?;
        const ty = parseType(p)?;
        return pushPat(p, Pattern{
            TypeMatch: TypeMatchPattern{ ident: first_id, ty: ty },
        });
    }
    const first_txt = p.pool.identText(p.source, first_id);
    if (std.mem.eql(u8, first_txt, "true")) {
        return pushPat(p, Pattern{ Lit: Lit{ Bool: true } });
    }
    if (std.mem.eql(u8, first_txt, "false")) {
        return pushPat(p, Pattern{ Lit: Lit{ Bool: false } });
    }
    if ((std.mem.eql(u8, first_txt, "Err") or std.mem.eql(u8, first_txt, "err") or std.mem.eql(u8, first_txt, "error")) and p.check(TokenKind.LParen)) {
        * = p.bump()?;
        p.in_paren_pattern += 1;
        defer { p.in_paren_pattern -= 1; }
        const first_p = parsePattern(p)?;
        if (p.check(TokenKind.Comma)) {
            * = p.bump()?;
            let pats = ManagedVec<u32>.init(p.alloc);
            pats.push(first_p) catch return ParseError.OutOfMemory;
            while (!p.check(TokenKind.RParen) and !p.isAtEnd()) {
                const sub = parsePattern(p)?;
                pats.push(sub) catch return ParseError.OutOfMemory;
                if (p.check(TokenKind.Comma)) {
                    * = p.bump()?;
                }
            }
            * = p.expect(TokenKind.RParen)?;
            const range = p.pool.pushIdList(pats.asSlice()) catch return ParseError.OutOfMemory;
            const tup = pushPat(p, Pattern{ Tuple: range })?;
            return pushPat(p, Pattern{ Err: tup });
        }
        * = p.expect(TokenKind.RParen)?;
        return pushPat(p, Pattern{ Err: first_p });
    }
    if ((std.mem.eql(u8, first_txt, "Ok") or std.mem.eql(u8, first_txt, "ok") or std.mem.eql(u8, first_txt, "Some") or std.mem.eql(u8, first_txt, "some")) and p.check(TokenKind.LParen)) {
        * = p.bump()?;
        p.in_paren_pattern += 1;
        defer { p.in_paren_pattern -= 1; }
        const first_p = parsePattern(p)?;
        if (p.check(TokenKind.Comma)) {
            * = p.bump()?;
            let pats = ManagedVec<u32>.init(p.alloc);
            pats.push(first_p) catch return ParseError.OutOfMemory;
            while (!p.check(TokenKind.RParen) and !p.isAtEnd()) {
                const sub = parsePattern(p)?;
                pats.push(sub) catch return ParseError.OutOfMemory;
                if (p.check(TokenKind.Comma)) {
                    * = p.bump()?;
                }
            }
            * = p.expect(TokenKind.RParen)?;
            const range = p.pool.pushIdList(pats.asSlice()) catch return ParseError.OutOfMemory;
            return pushPat(p, Pattern{ Tuple: range });
        }
        * = p.expect(TokenKind.RParen)?;
        const fp_node = p.pool.getPattern(first_p);
        switch (fp_node) {
            .Wildcard => {
                const uref = p.internSlice("_")?;
                return pushPat(p, Pattern{ Ident: Ident.new(first_id.span, uref) });
            },
            else => { return first_p; },
        }
    }
    if (p.check(TokenKind.Dot)) {
        * = p.bump()?;
        let enum_name = first_id;
        let variant_name = p.parseIdent()?;
        if (p.check(TokenKind.Dot)) {
            let full = OwnedBytes.init(p.alloc);
            full.appendSlice(first_txt) catch return ParseError.OutOfMemory;
            while (p.check(TokenKind.Dot)) {
                * = p.bump()?;
                const next = p.parseIdent()?;
                full.appendByte('.') catch return ParseError.OutOfMemory;
                full.appendSlice(p.pool.identText(p.source, variant_name)) catch return ParseError.OutOfMemory;
                variant_name = next;
            }
            const sym = p.internSlice(full.asSlice())?;
            enum_name = Ident.new(first_id.span, sym);
        }
        if (p.in_switch_arm > 0 and p.in_paren_pattern == 0 and p.check(TokenKind.Question)) {
            let full = OwnedBytes.init(p.alloc);
            full.appendSlice(p.pool.identText(p.source, enum_name)) catch return ParseError.OutOfMemory;
            full.appendByte('.') catch return ParseError.OutOfMemory;
            full.appendSlice(p.pool.identText(p.source, variant_name)) catch return ParseError.OutOfMemory;
            const sym = p.internSlice(full.asSlice())?;
            const full_id = Ident.new(Span.new(enum_name.span.start, variant_name.span.end), sym);
            const ref_ty = p.pool.pushType(TypeNode{ Ref: full_id }) catch return ParseError.OutOfMemory;
            const ty = parsePostfixTypeModifiers(p, ref_ty)?;
            return pushPat(p, Pattern{ Type: ty });
        }
        return parseEnumPayloadSuffix(p, enum_name.span, enum_name, variant_name);
    }
    if (p.in_switch_arm > 0 and p.in_paren_pattern == 0 and p.check(TokenKind.Question)) {
        const ref_ty = p.pool.pushType(TypeNode{ Ref: first_id }) catch return ParseError.OutOfMemory;
        const ty = parsePostfixTypeModifiers(p, ref_ty)?;
        return pushPat(p, Pattern{ Type: ty });
    }
    if (isUpperStart(first_txt) and p.check(TokenKind.LBrace)) {
        const fields = parseEnumFieldsBrace(p)?;
        const eid = p.pool.pushEnumPattern(EnumPattern{
            span: first_id.span,
            enum_name: first_id,
            variant_name: Ident.empty(),
            fields: fields,
            tuple_pats: null,
        }) catch return ParseError.OutOfMemory;
        return pushPat(p, Pattern{ Enum: eid });
    }
    return pushPat(p, Pattern{ Ident: first_id });
}
