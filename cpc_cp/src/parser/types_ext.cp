// cpc_cp/src/parser/types_ext.cp
// Non-recursive helper utilities for type parsing:
// type-start predicate, error-type RHS parsing, pointer qualifiers,
// inline container types, raw generic/call suffix scanning, and TypeNode -> string formatting.
// Source parity: cpc/src/parser/types.rs.

import std from "std";
import { OwnedBytes, ManagedVec } from "cap:col";
import { Span, NO_NODE } from "../span.cp";
import { Token, TokenKind } from "../token.cp";
import {
    StrRef, IdRange, Ident, TypeId, IdentId,
    ErrorType, ArraySize, TypeNode,
    BorrowTypeNode, AlignedType
} from "../ast.cp";
import { Parser, ParseError } from "./state.cp";

pub struct PtrQuals {
    pub qual: StrRef = StrRef.empty(),
    pub has_const: bool = false,
}

pub fn isTypeStart(kind: TokenKind): bool {
    return match (kind) {
        TokenKind.U8,
        TokenKind.I8,
        TokenKind.U16,
        TokenKind.I16,
        TokenKind.I32,
        TokenKind.U32,
        TokenKind.I64,
        TokenKind.U64,
        TokenKind.I128,
        TokenKind.U128,
        TokenKind.F32,
        TokenKind.F64,
        TokenKind.ISize,
        TokenKind.USize,
        TokenKind.String,
        TokenKind.Void,
        TokenKind.Any,
        TokenKind.Auto,
        TokenKind.Bool,
        TokenKind.CStr,
        TokenKind.Ident,
        TokenKind.LBracket,
        TokenKind.LBrace,
        TokenKind.Ampersand,
        TokenKind.Star,
        TokenKind.Question,
        TokenKind.Fn,
        TokenKind.At,
        TokenKind.ErrorKw,
        TokenKind.Bang,
        TokenKind.Struct,
        TokenKind.Union,
        TokenKind.Enum => true,
        else => false,
    };
}

pub fn isUpperStart(s: []const u8): bool {
    let i: usize = 0;
    while (i < s.len and s[i] == '_') : (i += 1) {}
    if (i >= s.len) return false;
    return s[i] >= 'A' and s[i] <= 'Z';
}

pub fn isLifetimeTargetStart(kind: TokenKind): bool {
    return match (kind) {
        TokenKind.Ident,
        TokenKind.Star,
        TokenKind.Ampersand,
        TokenKind.LBracket,
        TokenKind.Const,
        TokenKind.String,
        TokenKind.I32,
        TokenKind.U32,
        TokenKind.I64,
        TokenKind.U64,
        TokenKind.I128,
        TokenKind.U128,
        TokenKind.F32,
        TokenKind.F64,
        TokenKind.USize,
        TokenKind.Bool => true,
        else => false,
    };
}

pub fn isScalarOrIdentLifetimeTarget(kind: TokenKind): bool {
    return match (kind) {
        TokenKind.Ident,
        TokenKind.String,
        TokenKind.I32,
        TokenKind.U32,
        TokenKind.I64,
        TokenKind.U64,
        TokenKind.I128,
        TokenKind.U128,
        TokenKind.F32,
        TokenKind.F64,
        TokenKind.USize,
        TokenKind.Bool => true,
        else => false,
    };
}

pub fn isSliceElemStart(kind: TokenKind): bool {
    return match (kind) {
        TokenKind.U8,
        TokenKind.I8,
        TokenKind.U16,
        TokenKind.I16,
        TokenKind.I32,
        TokenKind.U32,
        TokenKind.I64,
        TokenKind.U64,
        TokenKind.I128,
        TokenKind.U128,
        TokenKind.ISize,
        TokenKind.USize,
        TokenKind.F32,
        TokenKind.F64,
        TokenKind.String,
        TokenKind.Void,
        TokenKind.Any,
        TokenKind.Bool,
        TokenKind.CStr,
        TokenKind.Ident,
        TokenKind.LBracket,
        TokenKind.LBrace,
        TokenKind.LParen,
        TokenKind.Star,
        TokenKind.Ampersand,
        TokenKind.TypeKw => true,
        else => false,
    };
}

pub fn isFixedArrayElemProbe(p: *Parser): bool {
    const k = p.peekKind();
    const is_prim = match (k) {
        TokenKind.U8,
        TokenKind.U16,
        TokenKind.U32,
        TokenKind.U64,
        TokenKind.I8,
        TokenKind.I16,
        TokenKind.I32,
        TokenKind.I64,
        TokenKind.USize,
        TokenKind.ISize,
        TokenKind.F32,
        TokenKind.F64,
        TokenKind.Bool,
        TokenKind.String,
        TokenKind.CStr,
        TokenKind.Star,
        TokenKind.Ampersand,
        TokenKind.LBracket => true,
        else => false,
    };
    if (is_prim) return true;
    if (k == TokenKind.Ident) {
        const txt = p.tokenText(p.peek());
        return txt.len > 0 and txt[0] >= 'A' and txt[0] <= 'Z';
    }
    return false;
}

pub fn consumeTrailingPtrBangOpt(p: *Parser): ParseError!bool {
    if (p.check(TokenKind.Question) and p.checkAt(1, TokenKind.Bang)) {
        * = p.bump()?;
        * = p.bump()?;
        return true;
    }
    if (p.check(TokenKind.Bang)) {
        * = p.bump()?;
        if (p.check(TokenKind.Question)) {
            * = p.bump()?;
            return true;
        }
    }
    return false;
}

pub fn trimAsciiSlice(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len and (s[start] == ' ' or s[start] == '\t' or s[start] == '\r' or s[start] == '\n')) : (start += 1) {}
    let end: usize = s.len;
    while (end > start and (s[end - 1] == ' ' or s[end - 1] == '\t' or s[end - 1] == '\r' or s[end - 1] == '\n')) : (end -= 1) {}
    return s[start..end];
}

pub fn appendUsize(out: *OwnedBytes, val: usize): ParseError!void {
    if (val == 0) {
        out.appendByte('0') catch return ParseError.OutOfMemory;
        return;
    }
    let digits: [32]u8 = [0; 32];
    let n: usize = 0;
    let cur = val;
    while (cur > 0) {
        digits[n] = ('0' as u8) + ((cur % 10) as u8);
        n += 1;
        cur = cur / 10;
    }
    while (n > 0) {
        n -= 1;
        out.appendByte(digits[n]) catch return ParseError.OutOfMemory;
    }
}

pub fn appendI128(out: *OwnedBytes, val: i128): ParseError!void {
    if (val == 0) {
        out.appendByte('0') catch return ParseError.OutOfMemory;
        return;
    }
    let neg = val < 0;
    if (neg) {
        out.appendByte('-') catch return ParseError.OutOfMemory;
    }
    let digits: [48]u8 = [0; 48];
    let n: usize = 0;
    let cur: u128 = if (neg) ((0 -% (val as u128))) else (val as u128);
    while (cur > 0) {
        digits[n] = ('0' as u8) + ((cur % 10) as u8);
        n += 1;
        cur = cur / 10;
    }
    while (n > 0) {
        n -= 1;
        out.appendByte(digits[n]) catch return ParseError.OutOfMemory;
    }
}

pub fn isErrorTypeRhsStart(p: *Parser): bool {
    const k = p.peekKind();
    if (k == TokenKind.Ident or k == TokenKind.ErrorKw) {
        return true;
    }
    if (k == TokenKind.LParen) {
        const snap = p.save();
        p.suppress_errors = true;
        * = p.bump() catch {
            p.restore(snap);
            return false;
        };
        let depth: i32 = 1;
        let has_union_pipe = false;
        while (!p.isAtEnd()) {
            const tk = p.peekKind();
            if (tk == TokenKind.LParen) {
                depth += 1;
            } else if (tk == TokenKind.RParen) {
                depth -= 1;
                if (depth == 0) break;
            } else if ((tk == TokenKind.Pipe or tk == TokenKind.PipePipe) and depth == 1) {
                has_union_pipe = true;
                break;
            } else if (tk == TokenKind.Semicolon) {
                break;
            }
            * = p.bump() catch break;
        }
        p.restore(snap);
        if (has_union_pipe) return true;
    }
    if (k == TokenKind.LBrace) {
        const snap = p.save();
        p.suppress_errors = true;
        * = p.bump() catch {
            p.restore(snap);
            return false;
        };
        let is_anon = false;
        if (p.check(TokenKind.Ident)) {
            * = p.bump() catch {
                p.restore(snap);
                return false;
            };
            if (p.check(TokenKind.Comma) or p.check(TokenKind.RBrace)) {
                is_anon = true;
            }
        }
        p.restore(snap);
        return is_anon;
    }
    return false;
}

fn formatAnonErrorName(p: *Parser, variant_ids: []const u32): ParseError!StrRef {
    let buf = OwnedBytes.init(p.alloc);
    buf.appendSlice("error{") catch return ParseError.OutOfMemory;
    let i: usize = 0;
    while (i < variant_ids.len) : (i += 1) {
        if (i > 0) {
            buf.appendSlice(", ") catch return ParseError.OutOfMemory;
        }
        const vid = p.pool.getIdent(variant_ids[i]);
        buf.appendSlice(p.pool.identText(p.source, vid)) catch return ParseError.OutOfMemory;
    }
    buf.appendByte('}') catch return ParseError.OutOfMemory;
    return p.internSlice(buf.asSlice());
}

pub fn parseErrorTypeRhs(p: *Parser): ParseError!ErrorType {
    if (p.check(TokenKind.LParen)) {
        * = p.bump()?;
        const err = parseErrorTypeRhs(p)?;
        * = p.expect(TokenKind.RParen)?;
        return err;
    }
    if (p.check(TokenKind.LBrace)) {
        * = p.bump()?;
        let variants = ManagedVec<u32>.init(p.alloc);
        while (!p.check(TokenKind.RBrace) and !p.isAtEnd()) {
            const vid = p.parseIdent()?;
            const id_idx = p.pool.pushIdent(vid) catch return ParseError.OutOfMemory;
            variants.push(id_idx) catch return ParseError.OutOfMemory;
            if (p.check(TokenKind.Comma)) {
                * = p.bump()?;
            }
        }
        * = p.expect(TokenKind.RBrace)?;
        const range = p.pool.pushIdList(variants.asSlice()) catch return ParseError.OutOfMemory;
        return ErrorType{ AnonSet: range };
    }
    if (p.check(TokenKind.Ident) or p.check(TokenKind.ErrorKw)) {
        let first = p.parseIdent()?;
        const first_text = p.pool.identText(p.source, first);
        if (std.mem.eql(u8, first_text, "Box") and p.check(TokenKind.Less)) {
            * = p.bump()?;
            if (p.check(TokenKind.Dyn)) {
                * = p.bump()?;
            }
            const tr = p.parseIdent()?;
            * = p.expect(TokenKind.Greater)?;
            return ErrorType{ BoxDyn: tr };
        }
        if (p.check(TokenKind.Dot)) {
            let full = OwnedBytes.init(p.alloc);
            full.appendSlice(first_text) catch return ParseError.OutOfMemory;
            let end_pos = first.span.end;
            while (p.check(TokenKind.Dot)) {
                * = p.bump()?;
                const next = p.parseIdent()?;
                full.appendByte('.') catch return ParseError.OutOfMemory;
                full.appendSlice(p.pool.identText(p.source, next)) catch return ParseError.OutOfMemory;
                end_pos = next.span.end;
            }
            const sym = p.internSlice(full.asSlice())?;
            first = Ident.new(Span.new(first.span.start, end_pos), sym);
        }
        if (p.check(TokenKind.Pipe) or p.check(TokenKind.PipePipe)) {
            let list = ManagedVec<u32>.init(p.alloc);
            const first_idx = p.pool.pushIdent(first) catch return ParseError.OutOfMemory;
            list.push(first_idx) catch return ParseError.OutOfMemory;
            while (p.check(TokenKind.Pipe) or p.check(TokenKind.PipePipe)) {
                * = p.bump()?;
                if (p.check(TokenKind.LBrace)) {
                    * = p.bump()?;
                    let variants = ManagedVec<u32>.init(p.alloc);
                    while (!p.check(TokenKind.RBrace) and !p.isAtEnd()) {
                        const v = p.parseIdent()?;
                        const vi = p.pool.pushIdent(v) catch return ParseError.OutOfMemory;
                        variants.push(vi) catch return ParseError.OutOfMemory;
                        if (p.check(TokenKind.Comma)) {
                            * = p.bump()?;
                        }
                    }
                    * = p.expect(TokenKind.RBrace)?;
                    const anon_sym = formatAnonErrorName(p, variants.asSlice())?;
                    const anon_idx = p.pool.pushIdent(Ident.new(Span.empty(), anon_sym)) catch return ParseError.OutOfMemory;
                    list.push(anon_idx) catch return ParseError.OutOfMemory;
                    continue;
                }
                let next = p.parseIdent()?;
                const next_text = p.pool.identText(p.source, next);
                if ((std.mem.eql(u8, next_text, "err") or std.mem.eql(u8, next_text, "error")) and p.check(TokenKind.LBrace)) {
                    * = p.bump()?;
                    let variants = ManagedVec<u32>.init(p.alloc);
                    while (!p.check(TokenKind.RBrace) and !p.isAtEnd()) {
                        const v = p.parseIdent()?;
                        const vi = p.pool.pushIdent(v) catch return ParseError.OutOfMemory;
                        variants.push(vi) catch return ParseError.OutOfMemory;
                        if (p.check(TokenKind.Comma)) {
                            * = p.bump()?;
                        }
                    }
                    * = p.expect(TokenKind.RBrace)?;
                    const anon_sym = formatAnonErrorName(p, variants.asSlice())?;
                    const anon_idx = p.pool.pushIdent(Ident.new(next.span, anon_sym)) catch return ParseError.OutOfMemory;
                    list.push(anon_idx) catch return ParseError.OutOfMemory;
                    continue;
                }
                if (p.check(TokenKind.Dot)) {
                    let full = OwnedBytes.init(p.alloc);
                    full.appendSlice(next_text) catch return ParseError.OutOfMemory;
                    let end_pos = next.span.end;
                    while (p.check(TokenKind.Dot)) {
                        * = p.bump()?;
                        const sub = p.parseIdent()?;
                        full.appendByte('.') catch return ParseError.OutOfMemory;
                        full.appendSlice(p.pool.identText(p.source, sub)) catch return ParseError.OutOfMemory;
                        end_pos = sub.span.end;
                    }
                    const sym = p.internSlice(full.asSlice())?;
                    next = Ident.new(Span.new(next.span.start, end_pos), sym);
                }
                const next_idx = p.pool.pushIdent(next) catch return ParseError.OutOfMemory;
                list.push(next_idx) catch return ParseError.OutOfMemory;
            }
            const range = p.pool.pushIdList(list.asSlice()) catch return ParseError.OutOfMemory;
            return ErrorType{ Union: range };
        }
        const final_text = p.pool.identText(p.source, first);
        if (std.mem.eql(u8, final_text, "Error") or
            std.mem.eql(u8, final_text, "error") or
            std.mem.eql(u8, final_text, "err") or
            std.mem.eql(u8, final_text, "Err"))
        {
            return ErrorType.DefaultError;
        }
        if (std.mem.eql(u8, final_text, "AnyErr") or
            std.mem.eql(u8, final_text, "anyErr") or
            std.mem.eql(u8, final_text, "anyerror"))
        {
            return ErrorType.AnyErr;
        }
        return ErrorType{ Named: first };
    }
    return ErrorType.DefaultError;
}

pub fn parsePtrQualifiers(p: *Parser): ParseError!PtrQuals {
    let qual = OwnedBytes.init(p.alloc);
    let has_const = false;
    while (true) {
        if (p.check(TokenKind.Const)) {
            * = p.bump()?;
            has_const = true;
            continue;
        }
        if (p.check(TokenKind.Ident)) {
            const tok = p.peek();
            const txt = p.tokenText(tok);
            if ((std.mem.eql(u8, txt, "align") or std.mem.eql(u8, txt, "addrspace")) and p.checkAt(1, TokenKind.LParen)) {
                * = p.bump()?; // align / addrspace
                * = p.bump()?; // '('
                const inner_start = p.peekSpan().start;
                let paren_depth: i32 = 1;
                let inner_end = inner_start;
                while (paren_depth > 0 and !p.isAtEnd()) {
                    const t = p.bump()?;
                    if (t.kind == TokenKind.LParen) {
                        paren_depth += 1;
                    } else if (t.kind == TokenKind.RParen) {
                        paren_depth -= 1;
                        if (paren_depth == 0) {
                            inner_end = t.span.start;
                            break;
                        }
                    }
                }
                const raw_arg = Span.new(inner_start, inner_end).slice(p.source);
                const arg_str = trimAsciiSlice(raw_arg);
                qual.appendSlice(txt) catch return ParseError.OutOfMemory;
                qual.appendByte('(') catch return ParseError.OutOfMemory;
                qual.appendSlice(arg_str) catch return ParseError.OutOfMemory;
                qual.appendSlice(") ") catch return ParseError.OutOfMemory;
                continue;
            }
            if (std.mem.eql(u8, txt, "volatile") or std.mem.eql(u8, txt, "allowzero")) {
                const next_k = p.peekKindAt(1);
                if (next_k == TokenKind.Const or isTypeStart(next_k)) {
                    * = p.bump()?;
                    qual.appendSlice(txt) catch return ParseError.OutOfMemory;
                    qual.appendByte(' ') catch return ParseError.OutOfMemory;
                    continue;
                }
            }
        }
        break;
    }
    const qref = if (qual.len == 0) StrRef.empty() else p.internSlice(qual.asSlice())?;
    return PtrQuals{
        qual: qref,
        has_const: has_const,
    };
}

pub fn applyPtrQualifiers(p: *Parser, elem_ty: TypeId, pq: PtrQuals): ParseError!TypeId {
    if (pq.qual.isEmpty()) {
        if (pq.has_const) {
            const needs_aligned_const = elem_ty != NO_NODE and switch (p.pool.getType(elem_ty)) {
                .Array, .BorrowType => true,
                else => false,
            };
            if (needs_aligned_const) {
                const qref = p.internSlice("const ")?;
                return p.pool.pushType(TypeNode{
                    Aligned: AlignedType{ qual: qref, inner: elem_ty },
                }) catch return ParseError.OutOfMemory;
            }
            return p.pool.pushType(TypeNode{
                BorrowType: BorrowTypeNode{
                    inner: elem_ty,
                    is_mut: false,
                    lifetimes: IdRange.empty(),
                },
            }) catch return ParseError.OutOfMemory;
        }
        return elem_ty;
    }
    let full_qual = pq.qual;
    if (pq.has_const) {
        let buf = OwnedBytes.init(p.alloc);
        buf.appendSlice(p.pool.strSlice(p.source, pq.qual)) catch return ParseError.OutOfMemory;
        buf.appendSlice("const ") catch return ParseError.OutOfMemory;
        full_qual = p.internSlice(buf.asSlice())?;
    }
    return p.pool.pushType(TypeNode{
        Aligned: AlignedType{
            qual: full_qual,
            inner: elem_ty,
        },
    }) catch return ParseError.OutOfMemory;
}

pub fn parseInlineContainerRaw(p: *Parser): ParseError!TypeId {
    const start = p.peekSpan().start;
    let brace_depth: i32 = 0;
    let paren_depth: i32 = 0;
    let had_brace = false;
    let end = start;
    while (!p.isAtEnd()) {
        const k = p.peekKind();
        if (k == TokenKind.LBrace) {
            brace_depth += 1;
            had_brace = true;
        } else if (k == TokenKind.RBrace) {
            brace_depth -= 1;
            if (brace_depth == 0 and paren_depth == 0 and had_brace) {
                const tok = p.bump()?;
                end = tok.span.end;
                break;
            }
        } else if (k == TokenKind.LParen) {
            paren_depth += 1;
        } else if (k == TokenKind.RParen) {
            if (paren_depth > 0) paren_depth -= 1;
        }
        const tok = p.bump()?;
        end = tok.span.end;
    }
    const raw_slice = trimAsciiSlice(Span.new(start, end).slice(p.source));
    const sym = p.internSlice(raw_slice)?;
    return p.pool.pushType(TypeNode{ Ref: Ident.new(Span.new(start, end), sym) }) catch return ParseError.OutOfMemory;
}

pub fn appendBalancedDelim(p: *Parser, open_kind: TokenKind, close_kind: TokenKind, open_ch: u8, close_ch: u8, buf: *OwnedBytes): ParseError!void {
    * = p.bump()?; // consume open
    buf.appendByte(open_ch) catch return ParseError.OutOfMemory;
    let depth: i32 = 1;
    let has_prev = false;
    let prev_end: u32 = 0;
    while (depth > 0 and !p.isAtEnd()) {
        const tok = p.bump()?;
        if (tok.kind == open_kind) {
            depth += 1;
        } else if (tok.kind == close_kind) {
            depth -= 1;
        }
        if (depth == 0) {
            buf.appendByte(close_ch) catch return ParseError.OutOfMemory;
            break;
        }
        if (has_prev and tok.span.start > prev_end) {
            buf.appendByte(' ') catch return ParseError.OutOfMemory;
        }
        buf.appendSlice(tok.span.slice(p.source)) catch return ParseError.OutOfMemory;
        has_prev = true;
        prev_end = tok.span.end;
    }
}

pub fn appendTypeChainSuffix(p: *Parser, buf: *OwnedBytes): ParseError!void {
    while (true) {
        if (p.check(TokenKind.Dot)) {
            * = p.bump()?;
            const next = p.parseIdent()?;
            buf.appendByte('.') catch return ParseError.OutOfMemory;
            buf.appendSlice(p.pool.identText(p.source, next)) catch return ParseError.OutOfMemory;
        } else if (p.check(TokenKind.LParen)) {
            appendBalancedDelim(p, TokenKind.LParen, TokenKind.RParen, '(', ')', buf)?;
        } else if (p.check(TokenKind.Less)) {
            appendBalancedDelim(p, TokenKind.Less, TokenKind.Greater, '<', '>', buf)?;
        } else {
            break;
        }
    }
}

pub fn parseSentinelToken(p: *Parser): ParseError!StrRef {
    const tok = p.bump()?;
    if (tok.kind == TokenKind.IntLiteral) {
        let buf = OwnedBytes.init(p.alloc);
        appendI128(&buf, tok.int_val)?;
        return p.internSlice(buf.asSlice());
    }
    if (tok.kind == TokenKind.Ident) {
        return p.internToken(tok);
    }
    if (tok.kind == TokenKind.Null) {
        return p.internSlice("null");
    }
    return p.internSlice("0");
}

pub fn isTypeOptional(p: *Parser, ty_id: TypeId): bool {
    if (ty_id == NO_NODE) return false;
    const node = p.pool.getType(ty_id);
    switch (node) {
        .Optional => { return true; },
        else => { return false; },
    }
}

pub fn unwrapOptionalType(p: *Parser, ty_id: TypeId): TypeId {
    const node = p.pool.getType(ty_id);
    switch (node) {
        .Optional inner => { return inner; },
        else => { return ty_id; },
    }
}

pub fn typeToStr(p: *Parser, ty_id: TypeId, out: *OwnedBytes): ParseError!void {
    if (ty_id == NO_NODE) {
        out.appendSlice("any") catch return ParseError.OutOfMemory;
        return;
    }
    const node = p.pool.getType(ty_id);
    switch (node) {
        .U8 => { out.appendSlice("u8") catch return ParseError.OutOfMemory; },
        .I8 => { out.appendSlice("i8") catch return ParseError.OutOfMemory; },
        .U16 => { out.appendSlice("u16") catch return ParseError.OutOfMemory; },
        .I16 => { out.appendSlice("i16") catch return ParseError.OutOfMemory; },
        .I32 => { out.appendSlice("i32") catch return ParseError.OutOfMemory; },
        .U32 => { out.appendSlice("u32") catch return ParseError.OutOfMemory; },
        .I64 => { out.appendSlice("i64") catch return ParseError.OutOfMemory; },
        .U64 => { out.appendSlice("u64") catch return ParseError.OutOfMemory; },
        .I128 => { out.appendSlice("i128") catch return ParseError.OutOfMemory; },
        .U128 => { out.appendSlice("u128") catch return ParseError.OutOfMemory; },
        .ISize => { out.appendSlice("isize") catch return ParseError.OutOfMemory; },
        .USize => { out.appendSlice("usize") catch return ParseError.OutOfMemory; },
        .F32 => { out.appendSlice("f32") catch return ParseError.OutOfMemory; },
        .F64 => { out.appendSlice("f64") catch return ParseError.OutOfMemory; },
        .Bool => { out.appendSlice("bool") catch return ParseError.OutOfMemory; },
        .String => { out.appendSlice("string") catch return ParseError.OutOfMemory; },
        .Void => { out.appendSlice("void") catch return ParseError.OutOfMemory; },
        .Any => { out.appendSlice("any") catch return ParseError.OutOfMemory; },
        .Auto => { out.appendSlice("auto") catch return ParseError.OutOfMemory; },
        .PID => { out.appendSlice("PID") catch return ParseError.OutOfMemory; },
        .CStr => { out.appendSlice("cstr") catch return ParseError.OutOfMemory; },
        .Array inner => {
            out.appendByte('[') catch return ParseError.OutOfMemory;
            typeToStr(p, inner, out)?;
            out.appendByte(']') catch return ParseError.OutOfMemory;
        },
        .FixedArray fa => {
            out.appendByte('[') catch return ParseError.OutOfMemory;
            typeToStr(p, fa.elem, out)?;
            out.appendSlice("; ") catch return ParseError.OutOfMemory;
            switch (fa.size) {
                .Literal n => { appendUsize(out, n)?; },
                .Ident id => { out.appendSlice(p.pool.identText(p.source, id)) catch return ParseError.OutOfMemory; },
                .Expr s => { out.appendSlice(p.pool.strSlice(p.source, s)) catch return ParseError.OutOfMemory; },
            }
            out.appendByte(']') catch return ParseError.OutOfMemory;
        },
        .RawPtr rp => {
            let i: usize = 0;
            while (i < rp.depth) : (i += 1) {
                out.appendByte('*') catch return ParseError.OutOfMemory;
            }
            const inner_node = p.pool.getType(rp.inner);
            switch (inner_node) {
                .Optional => {
                    out.appendByte('(') catch return ParseError.OutOfMemory;
                    typeToStr(p, rp.inner, out)?;
                    out.appendByte(')') catch return ParseError.OutOfMemory;
                },
                .BorrowType b => {
                    if (!b.is_mut and isTypeOptional(p, b.inner)) {
                        out.appendSlice("const (") catch return ParseError.OutOfMemory;
                        typeToStr(p, b.inner, out)?;
                        out.appendByte(')') catch return ParseError.OutOfMemory;
                    } else {
                        typeToStr(p, rp.inner, out)?;
                    }
                },
                .Aligned a => {
                    if (isTypeOptional(p, a.inner)) {
                        out.appendSlice(p.pool.strSlice(p.source, a.qual)) catch return ParseError.OutOfMemory;
                        out.appendByte('(') catch return ParseError.OutOfMemory;
                        typeToStr(p, a.inner, out)?;
                        out.appendByte(')') catch return ParseError.OutOfMemory;
                    } else {
                        typeToStr(p, rp.inner, out)?;
                    }
                },
                else => {
                    typeToStr(p, rp.inner, out)?;
                },
            }
            out.appendByte('!') catch return ParseError.OutOfMemory;
        },
        .BorrowType bt => {
            if (bt.is_mut) {
                out.appendByte('*') catch return ParseError.OutOfMemory;
            } else {
                out.appendSlice("const ") catch return ParseError.OutOfMemory;
            }
            if (isTypeOptional(p, bt.inner)) {
                out.appendByte('(') catch return ParseError.OutOfMemory;
                typeToStr(p, bt.inner, out)?;
                out.appendByte(')') catch return ParseError.OutOfMemory;
            } else {
                typeToStr(p, bt.inner, out)?;
            }
        },
        .ManyRawPtr inner => {
            out.appendSlice("[*]") catch return ParseError.OutOfMemory;
            typeToStr(p, inner, out)?;
        },
        .CPtr inner => {
            out.appendSlice("[*c]") catch return ParseError.OutOfMemory;
            typeToStr(p, inner, out)?;
        },
        .SentinelPtr sp => {
            out.appendSlice("[*:") catch return ParseError.OutOfMemory;
            out.appendSlice(p.pool.strSlice(p.source, sp.sentinel)) catch return ParseError.OutOfMemory;
            out.appendByte(']') catch return ParseError.OutOfMemory;
            typeToStr(p, sp.inner, out)?;
        },
        .SentinelSlice ss => {
            const s_txt = p.pool.strSlice(p.source, ss.sentinel);
            out.appendSlice("[:") catch return ParseError.OutOfMemory;
            if (std.mem.endsWith(u8, s_txt, ":const")) {
                out.appendSlice(s_txt[0 .. s_txt.len - 6]) catch return ParseError.OutOfMemory;
                out.appendSlice("]const ") catch return ParseError.OutOfMemory;
            } else {
                out.appendSlice(s_txt) catch return ParseError.OutOfMemory;
                out.appendByte(']') catch return ParseError.OutOfMemory;
            }
            typeToStr(p, ss.inner, out)?;
        },
        .Optional inner => {
            const in_node = p.pool.getType(inner);
            switch (in_node) {
                .BorrowType => {
                    out.appendByte('(') catch return ParseError.OutOfMemory;
                    typeToStr(p, inner, out)?;
                    out.appendSlice(")?") catch return ParseError.OutOfMemory;
                },
                else => {
                    typeToStr(p, inner, out)?;
                    out.appendByte('?') catch return ParseError.OutOfMemory;
                },
            }
        },
        .Shared inner => {
            out.appendSlice("Shared<") catch return ParseError.OutOfMemory;
            typeToStr(p, inner, out)?;
            out.appendByte('>') catch return ParseError.OutOfMemory;
        },
        .Aligned al => {
            out.appendSlice(p.pool.strSlice(p.source, al.qual)) catch return ParseError.OutOfMemory;
            typeToStr(p, al.inner, out)?;
        },
        .Ref id => {
            out.appendSlice(p.pool.identText(p.source, id)) catch return ParseError.OutOfMemory;
        },
        .Conditional ct => {
            out.appendSlice("@if (...) ") catch return ParseError.OutOfMemory;
            typeToStr(p, ct.then_ty, out)?;
            out.appendSlice(" else ") catch return ParseError.OutOfMemory;
            typeToStr(p, ct.else_ty, out)?;
        },
        else => {
            out.appendSlice("any") catch return ParseError.OutOfMemory;
        },
    }
}
