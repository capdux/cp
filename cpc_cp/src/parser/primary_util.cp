// cpc_cp/src/parser/primary_util.cp
// Shared parser utilities: string/span/sub-lexer helpers, expression span & member-path
// queries, and self-contained type/error-type/fn-signature/ptr-qualifier helpers.
// Source parity: cpc/src/parser/{mod,types}.rs.

import std from "std";
import { OwnedBytes, ManagedVec } from "cap:col";
import { Span, NO_NODE } from "../span.cp";
import { Token, TokenKind } from "../token.cp";
import { LexerOutput } from "../lexer.cp";
import {
    StrRef, IdRange, Ident,
    ExprId, TypeId,
    TypeNode, ErrorType, ArraySize, FixedArrayType, FnType,
    BorrowTypeNode, AlignedType
} from "../ast.cp";
import { Parser, ParseError } from "./state.cp";
import { parseType } from "./types.cp";

// ============================================================================
// Small String & Span Utilities
// ============================================================================

pub fn isUpperTypeLike(s: []const u8): bool {
    let i: usize = 0;
    while (i < s.len and s[i] == '_') : (i += 1) {}
    if (i >= s.len) return false;
    return s[i] >= 'A' and s[i] <= 'Z';
}

pub fn trimSlice(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len and (s[start] == ' ' or s[start] == '\t' or s[start] == '\n' or s[start] == '\r')) : (start += 1) {}
    let end: usize = s.len;
    while (end > start and (s[end - 1] == ' ' or s[end - 1] == '\t' or s[end - 1] == '\n' or s[end - 1] == '\r')) : (end -= 1) {}
    return s[start..end];
}

pub fn sourceSlice(p: *Parser, start: u32, end: u32): []const u8 {
    const s = start as usize;
    const e = end as usize;
    if (s >= p.source.len or e <= s) return &.{};
    const ce = if (e > p.source.len) p.source.len else e;
    return p.source[s..ce];
}

pub fn hasNewlineBetween(p: *Parser, from_pos: u32, to_pos: u32): bool {
    if (to_pos < from_pos) return false;
    const sl = sourceSlice(p, from_pos, to_pos);
    let i: usize = 0;
    while (i < sl.len) : (i += 1) {
        if (sl[i] == '\n') return true;
    }
    return false;
}

pub fn exprRightSpan(p: *Parser, expr_id: ExprId): Span {
    if (expr_id == NO_NODE) return Span.empty();
    const node = p.pool.getExpr(expr_id);
    switch (node) {
        .Ident id => { return id.span; },
        .Lit => { return Span.empty(); },
        .Bin b => { return exprRightSpan(p, b.right); },
        .Call c => { return Span.new(0, c.span.end); },
        .OptCall c => { return Span.new(0, c.span.end); },
        .New c => { return Span.new(0, c.span.end); },
        .Member mid => { return p.pool.getMemberExpr(mid).span; },
        .OptMember mid => { return p.pool.getMemberExpr(mid).span; },
        .Slice s => { return s.span; },
        .Match mid => { return p.pool.getMatchExpr(mid).span; },
        .Spawn sid => { return p.pool.getSpawnExpr(sid).span; },
        .Receive => { return Span.empty(); },
        .Zig z => { return z.span; },
        .Question e => { return exprRightSpan(p, e); },
        .ErrWrap e => { return exprRightSpan(p, e); },
        .BoxNew e => { return exprRightSpan(p, e); },
        .Unwrap e => { return exprRightSpan(p, e); },
        .QuestionFallback qf => { return exprRightSpan(p, qf.fallback); },
        .NullCoalesce nc => { return exprRightSpan(p, nc.right); },
        .Catch cid => { return exprRightSpan(p, p.pool.getCatchExpr(cid).expr); },
        .Downcast did => { return p.pool.getDowncastExpr(did).target_ty.span; },
        .Array => { return Span.empty(); },
        .ArrayRepeat ar => { return exprRightSpan(p, ar.count); },
        .Object => { return Span.empty(); },
        .Dict => { return Span.empty(); },
        .Index idx => { return exprRightSpan(p, idx.index); },
        .Arrow aid => { return p.pool.getArrowExpr(aid).span; },
        .EnumInit eid => { return p.pool.getEnumInit(eid).span; },
        .Template tid => { return p.pool.getTemplate(tid).span; },
        .Await e => { return exprRightSpan(p, e); },
        .Move e => { return exprRightSpan(p, e); },
        .Borrow b => { return exprRightSpan(p, b.expr); },
        .Builtin b => { return b.span; },
        .ReflectType rt => { return rt.span; },
        .ReflectOf ro => { return ro.span; },
        .TypeVal tv => { return tv.span; },
        .PipePlaceholder sp => { return sp; },
        .Range r => { return r.span; },
        .Cast c => { return c.span; },
        .Deref d => { return exprRightSpan(p, d); },
        .BitNot d => { return exprRightSpan(p, d); },
        .Neg d => { return exprRightSpan(p, d); },
        .Unsafe b => { return b.span; },
        .Comptime b => { return b.span; },
        .Arena b => { return b.span; },
        .ComptimeExpr e => { return exprRightSpan(p, e); },
        .If iid => { return p.pool.getIfExpr(iid).span; },
        .Continue sp => { return sp; },
        .LabeledContinue lcid => { return p.pool.getLabeledContinue(lcid).span; },
        .Break br => {
            if (br.value != NO_NODE) return exprRightSpan(p, br.value);
            return br.span;
        },
        .LabeledBreak lbid => {
            const lb = p.pool.getLabeledBreak(lbid);
            if (lb.value != NO_NODE) return exprRightSpan(p, lb.value);
            return lb.span;
        },
        .LabeledBlock lkid => { return p.pool.getLabeledBlock(lkid).block.span; },
        .While wh => { return p.pool.getWhileStmt(wh.stmt).span; },
        .Return ret => {
            if (ret.value != NO_NODE) return exprRightSpan(p, ret.value);
            return ret.span;
        },
        .InlineAsm ia => { return ia.span; },
        .ComptimeMap cm => { return cm.span; },
    }
}

pub fn exprToMemberStr(p: *Parser, expr_id: ExprId, out: *OwnedBytes): ParseError!bool {
    if (expr_id == NO_NODE) return false;
    const node = p.pool.getExpr(expr_id);
    switch (node) {
        .Ident id => {
            const txt = p.pool.identText(p.source, id);
            out.appendSlice(txt) catch return ParseError.OutOfMemory;
            return true;
        },
        .Member mid => {
            const m = p.pool.getMemberExpr(mid);
            if (!exprToMemberStr(p, m.obj, out)?) return false;
            out.appendByte('.') catch return ParseError.OutOfMemory;
            const ptxt = p.pool.identText(p.source, m.prop);
            out.appendSlice(ptxt) catch return ParseError.OutOfMemory;
            return true;
        },
        else => { return false; },
    }
}

/// Ensure all tokens in a temporary LexerOutput have `in_pool = true` so that
/// any `internToken` called during sub-parsing copies strings into `AstPool.string_pool`.
pub fn poolifySubTokens(src: []const u8, lex_out: *LexerOutput): ParseError!void {
    let i: usize = 0;
    while (i < lex_out.tokens.len) : (i += 1) {
        let tok = lex_out.tokens.items[i];
        if (!tok.in_pool) {
            const txt = tok.text(src, lex_out.string_pool.asSlice());
            if (txt.len > 0) {
                const start = lex_out.string_pool.len as u32;
                lex_out.string_pool.appendSlice(txt) catch return ParseError.OutOfMemory;
                tok.data_start = start;
                tok.data_len = txt.len as u32;
                tok.in_pool = true;
                lex_out.tokens.items[i] = tok;
            }
        }
    }
}

// ============================================================================
// Type Formatting & Local Type Helpers (for primary/decl/expr/container)
// ============================================================================

pub fn isTypeStartKind(k: TokenKind): bool {
    return match (k) {
        TokenKind.U8, TokenKind.I8, TokenKind.U16, TokenKind.I16,
        TokenKind.I32, TokenKind.U32, TokenKind.I64, TokenKind.U64,
        TokenKind.I128, TokenKind.U128, TokenKind.F32, TokenKind.F64,
        TokenKind.ISize, TokenKind.USize, TokenKind.String, TokenKind.Void,
        TokenKind.Any, TokenKind.Bool, TokenKind.CStr, TokenKind.Ident,
        TokenKind.LBracket, TokenKind.LBrace, TokenKind.Ampersand,
        TokenKind.Star, TokenKind.Question, TokenKind.Fn, TokenKind.At,
        TokenKind.ErrorKw, TokenKind.Bang, TokenKind.Struct, TokenKind.Union,
        TokenKind.Enum => true,
        else => false,
    };
}

pub fn typeToStr(p: *Parser, ty_id: TypeId, out: *OwnedBytes): ParseError!void {
    if (ty_id == NO_NODE) {
        out.appendSlice("void") catch return ParseError.OutOfMemory;
        return;
    }
    const ty = p.pool.getType(ty_id);
    switch (ty) {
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
        .Any => { out.appendSlice("anytype") catch return ParseError.OutOfMemory; },
        .CStr => { out.appendSlice("cstr") catch return ParseError.OutOfMemory; },
        .Auto => { out.appendSlice("auto") catch return ParseError.OutOfMemory; },
        .PID => { out.appendSlice("PID") catch return ParseError.OutOfMemory; },
        .Unknown => { out.appendSlice("unknown") catch return ParseError.OutOfMemory; },
        .Ref id => {
            out.appendSlice(p.pool.identText(p.source, id)) catch return ParseError.OutOfMemory;
        },
        .Array elem => {
            out.appendSlice("[]") catch return ParseError.OutOfMemory;
            typeToStr(p, elem, out)?;
        },
        .FixedArray fa => {
            out.appendByte('[') catch return ParseError.OutOfMemory;
            switch (fa.size) {
                .Literal n => {
                    let buf: [32]u8 = undefined;
                    const s = std.fmt.bufPrint(&buf, "{d}", .{n}) catch "0";
                    out.appendSlice(s) catch return ParseError.OutOfMemory;
                },
                .Ident id => {
                    out.appendSlice(p.pool.identText(p.source, id)) catch return ParseError.OutOfMemory;
                },
                .Expr sr => {
                    out.appendSlice(p.pool.strSlice(p.source, sr)) catch return ParseError.OutOfMemory;
                },
            }
            out.appendByte(']') catch return ParseError.OutOfMemory;
            typeToStr(p, fa.elem, out)?;
        },
        .Optional inner => {
            typeToStr(p, inner, out)?;
            out.appendByte('?') catch return ParseError.OutOfMemory;
        },
        .ErrorUnion inner => {
            out.appendByte('!') catch return ParseError.OutOfMemory;
            typeToStr(p, inner, out)?;
        },
        .ResultType rt => {
            out.appendByte('!') catch return ParseError.OutOfMemory;
            typeToStr(p, rt.ok_ty, out)?;
        },
        .BorrowType bt => {
            if (bt.is_mut) {
                out.appendByte('*') catch return ParseError.OutOfMemory;
            } else {
                out.appendByte('&') catch return ParseError.OutOfMemory;
            }
            typeToStr(p, bt.inner, out)?;
        },
        .RawPtr rp => {
            let d: usize = 0;
            while (d < rp.depth) : (d += 1) {
                out.appendByte('*') catch return ParseError.OutOfMemory;
            }
            typeToStr(p, rp.inner, out)?;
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
            out.appendSlice("[:") catch return ParseError.OutOfMemory;
            out.appendSlice(p.pool.strSlice(p.source, ss.sentinel)) catch return ParseError.OutOfMemory;
            out.appendByte(']') catch return ParseError.OutOfMemory;
            typeToStr(p, ss.inner, out)?;
        },
        .Aligned al => {
            out.appendSlice(p.pool.strSlice(p.source, al.qual)) catch return ParseError.OutOfMemory;
            typeToStr(p, al.inner, out)?;
        },
        else => {
            out.appendSlice("T") catch return ParseError.OutOfMemory;
        },
    }
}

pub fn isErrorTypeRhsStart(p: *Parser): bool {
    const k = p.peekKind();
    if (k == TokenKind.Ident or k == TokenKind.ErrorKw) return true;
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
            const cur = p.peekKind();
            if (cur == TokenKind.LParen) {
                depth += 1;
            } else if (cur == TokenKind.RParen) {
                depth -= 1;
                if (depth == 0) break;
            } else if ((cur == TokenKind.Pipe or cur == TokenKind.PipePipe) and depth == 1) {
                has_union_pipe = true;
                break;
            } else if (cur == TokenKind.Semicolon) {
                break;
            }
            * = p.bump() catch break;
        }
        p.restore(snap);
        return has_union_pipe;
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
            * = p.bump() catch {};
            const nk = p.peekKind();
            if (nk == TokenKind.Comma or nk == TokenKind.RBrace) {
                is_anon = true;
            }
        }
        p.restore(snap);
        return is_anon;
    }
    return false;
}

pub fn parseErrorTypeRhs(p: *Parser): ParseError!ErrorType {
    if (p.check(TokenKind.LParen)) {
        * = p.bump()?;
        const err_ty = parseErrorTypeRhs(p)?;
        * = p.expect(TokenKind.RParen)?;
        return err_ty;
    }
    if (p.check(TokenKind.LBrace)) {
        * = p.bump()?;
        let variants = ManagedVec<u32>.init(p.alloc);
        while (!p.check(TokenKind.RBrace) and !p.isAtEnd()) {
            const vid = p.parseIdent()?;
            const id_idx = p.pool.pushIdent(vid) catch return ParseError.OutOfMemory;
            variants.push(id_idx) catch return ParseError.OutOfMemory;
            if (p.check(TokenKind.Comma)) * = p.bump()?;
        }
        * = p.expect(TokenKind.RBrace)?;
        const range = p.pool.pushIdList(variants.asSlice()) catch return ParseError.OutOfMemory;
        return ErrorType{ AnonSet: range };
    }
    if (p.check(TokenKind.Ident) or p.check(TokenKind.ErrorKw)) {
        let first = p.parseIdent()?;
        const first_txt = p.pool.identText(p.source, first);
        if (std.mem.eql(u8, first_txt, "Box") and p.check(TokenKind.Less)) {
            * = p.bump()?;
            if (p.check(TokenKind.Dyn)) * = p.bump()?;
            const tr = p.parseIdent()?;
            * = p.expect(TokenKind.Greater)?;
            return ErrorType{ BoxDyn: tr };
        }
        if (p.check(TokenKind.Dot)) {
            let name_buf = OwnedBytes.init(p.alloc);
            name_buf.appendSlice(first_txt) catch return ParseError.OutOfMemory;
            let end_pos = first.span.end;
            while (p.check(TokenKind.Dot)) {
                * = p.bump()?;
                const seg = p.parseMemberIdent()?;
                name_buf.appendByte('.') catch return ParseError.OutOfMemory;
                name_buf.appendSlice(p.pool.identText(p.source, seg)) catch return ParseError.OutOfMemory;
                end_pos = seg.span.end;
            }
            const sym = p.internSlice(name_buf.asSlice())?;
            first = Ident.new(Span.new(first.span.start, end_pos), sym);
        }
        if (p.check(TokenKind.Pipe) or p.check(TokenKind.PipePipe)) {
            let list = ManagedVec<u32>.init(p.alloc);
            const first_id = p.pool.pushIdent(first) catch return ParseError.OutOfMemory;
            list.push(first_id) catch return ParseError.OutOfMemory;
            while (p.check(TokenKind.Pipe) or p.check(TokenKind.PipePipe)) {
                * = p.bump()?;
                if (p.check(TokenKind.LBrace)) {
                    * = p.bump()?;
                    let anon_buf = OwnedBytes.init(p.alloc);
                    anon_buf.appendSlice("error{") catch return ParseError.OutOfMemory;
                    let idx_v: usize = 0;
                    while (!p.check(TokenKind.RBrace) and !p.isAtEnd()) {
                        const v = p.parseIdent()?;
                        if (idx_v > 0) anon_buf.appendSlice(", ") catch return ParseError.OutOfMemory;
                        anon_buf.appendSlice(p.pool.identText(p.source, v)) catch return ParseError.OutOfMemory;
                        idx_v += 1;
                        if (p.check(TokenKind.Comma)) * = p.bump()?;
                    }
                    * = p.expect(TokenKind.RBrace)?;
                    anon_buf.appendByte('}') catch return ParseError.OutOfMemory;
                    const sym = p.internSlice(anon_buf.asSlice())?;
                    const aid = p.pool.pushIdent(Ident.new(Span.empty(), sym)) catch return ParseError.OutOfMemory;
                    list.push(aid) catch return ParseError.OutOfMemory;
                    continue;
                }
                let next_id = p.parseIdent()?;
                const next_txt = p.pool.identText(p.source, next_id);
                if ((std.mem.eql(u8, next_txt, "err") or std.mem.eql(u8, next_txt, "error")) and p.check(TokenKind.LBrace)) {
                    * = p.bump()?;
                    let anon_buf = OwnedBytes.init(p.alloc);
                    anon_buf.appendSlice("error{") catch return ParseError.OutOfMemory;
                    let idx_v: usize = 0;
                    while (!p.check(TokenKind.RBrace) and !p.isAtEnd()) {
                        const v = p.parseIdent()?;
                        if (idx_v > 0) anon_buf.appendSlice(", ") catch return ParseError.OutOfMemory;
                        anon_buf.appendSlice(p.pool.identText(p.source, v)) catch return ParseError.OutOfMemory;
                        idx_v += 1;
                        if (p.check(TokenKind.Comma)) * = p.bump()?;
                    }
                    * = p.expect(TokenKind.RBrace)?;
                    anon_buf.appendByte('}') catch return ParseError.OutOfMemory;
                    const sym = p.internSlice(anon_buf.asSlice())?;
                    const aid = p.pool.pushIdent(Ident.new(next_id.span, sym)) catch return ParseError.OutOfMemory;
                    list.push(aid) catch return ParseError.OutOfMemory;
                    continue;
                }
                if (p.check(TokenKind.Dot)) {
                    let sub_buf = OwnedBytes.init(p.alloc);
                    sub_buf.appendSlice(next_txt) catch return ParseError.OutOfMemory;
                    let end_p = next_id.span.end;
                    while (p.check(TokenKind.Dot)) {
                        * = p.bump()?;
                        const sub = p.parseMemberIdent()?;
                        sub_buf.appendByte('.') catch return ParseError.OutOfMemory;
                        sub_buf.appendSlice(p.pool.identText(p.source, sub)) catch return ParseError.OutOfMemory;
                        end_p = sub.span.end;
                    }
                    const sym = p.internSlice(sub_buf.asSlice())?;
                    next_id = Ident.new(Span.new(next_id.span.start, end_p), sym);
                }
                const nid = p.pool.pushIdent(next_id) catch return ParseError.OutOfMemory;
                list.push(nid) catch return ParseError.OutOfMemory;
            }
            const range = p.pool.pushIdList(list.asSlice()) catch return ParseError.OutOfMemory;
            return ErrorType{ Union: range };
        }
        const ftxt = p.pool.identText(p.source, first);
        if (std.mem.eql(u8, ftxt, "Error") or std.mem.eql(u8, ftxt, "error") or std.mem.eql(u8, ftxt, "err") or std.mem.eql(u8, ftxt, "Err")) {
            return ErrorType.DefaultError;
        }
        if (std.mem.eql(u8, ftxt, "AnyErr") or std.mem.eql(u8, ftxt, "anyErr") or std.mem.eql(u8, ftxt, "anyerror")) {
            return ErrorType.AnyErr;
        }
        return ErrorType{ Named: first };
    }
    return ErrorType.DefaultError;
}

pub fn parseFnTypeSig(p: *Parser, is_c: bool): ParseError!TypeId {
    * = p.expect(TokenKind.Fn)?;
    return parseFnTypeSigBody(p, is_c);
}

pub fn parseFnTypeSigBody(p: *Parser, is_c_in: bool): ParseError!TypeId {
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
                const is_delim = nk == TokenKind.Colon or nk == TokenKind.Comma or nk == TokenKind.RParen;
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
            * = p.bump()?;
            * = p.bump()?;
        }
        let ty = parseType(p)?;
        if (is_comptime or is_noalias) {
            let buf = OwnedBytes.init(p.alloc);
            if (is_comptime) buf.appendSlice("comptime ") catch return ParseError.OutOfMemory;
            if (is_noalias) buf.appendSlice("noalias ") catch return ParseError.OutOfMemory;
            typeToStr(p, ty, &buf)?;
            const sym = p.internSlice(buf.asSlice())?;
            ty = p.pool.pushType(TypeNode{ Ref: Ident.new(p.peekSpan(), sym) }) catch return ParseError.OutOfMemory;
        }
        param_types.push(ty) catch return ParseError.OutOfMemory;
        if (p.check(TokenKind.Comma)) * = p.bump()?;
    }
    * = p.expect(TokenKind.RParen)?;
    if (p.check(TokenKind.Ident) and std.mem.eql(u8, p.tokenText(p.peek()), "callconv")) {
        * = p.bump()?;
        if (p.check(TokenKind.LParen)) {
            * = p.bump()?;
            let conv_buf = OwnedBytes.init(p.alloc);
            let depth: u32 = 1;
            while (depth > 0 and !p.isAtEnd()) {
                const tok = p.bump()?;
                if (tok.kind == TokenKind.LParen) {
                    depth += 1;
                    conv_buf.appendByte('(') catch return ParseError.OutOfMemory;
                } else if (tok.kind == TokenKind.RParen) {
                    depth -= 1;
                    if (depth > 0) conv_buf.appendByte(')') catch return ParseError.OutOfMemory;
                } else if (tok.kind == TokenKind.Dot) {
                    conv_buf.appendByte('.') catch return ParseError.OutOfMemory;
                } else if (tok.kind == TokenKind.Ident) {
                    conv_buf.appendSlice(p.tokenText(tok)) catch return ParseError.OutOfMemory;
                }
            }
            const cs = conv_buf.asSlice();
            if (std.mem.eql(u8, cs, ".c") or std.mem.eql(u8, cs, "c") or std.mem.eql(u8, cs, ".C") or std.mem.eql(u8, cs, "C")) {
                is_c = true;
            }
        }
    }
    let ret_ty: TypeId = NO_NODE;
    if (p.check(TokenKind.Colon) or p.check(TokenKind.Arrow)) {
        * = p.bump()?;
        ret_ty = parseType(p)?;
    } else if (isTypeStartKind(p.peekKind()) or p.check(TokenKind.LParen)) {
        ret_ty = parseType(p)?;
    } else {
        ret_ty = p.pool.pushType(TypeNode.Void) catch return ParseError.OutOfMemory;
    }
    const prange = p.pool.pushIdList(param_types.asSlice()) catch return ParseError.OutOfMemory;
    if (is_c) {
        return p.pool.pushType(TypeNode{ CFn: FnType{ params: prange, ret: ret_ty } }) catch return ParseError.OutOfMemory;
    }
    return p.pool.pushType(TypeNode{ Fn: FnType{ params: prange, ret: ret_ty } }) catch return ParseError.OutOfMemory;
}

pub fn parsePtrQualifiers(p: *Parser, out_qual: *OwnedBytes): ParseError!bool {
    let has_const = false;
    while (true) {
        if (p.check(TokenKind.Const)) {
            * = p.bump()?;
            has_const = true;
            continue;
        }
        if (p.check(TokenKind.Ident)) {
            const id_txt = p.tokenText(p.peek());
            if ((std.mem.eql(u8, id_txt, "align") or std.mem.eql(u8, id_txt, "addrspace")) and p.checkAt(1, TokenKind.LParen)) {
                * = p.bump()?;
                * = p.bump()?;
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
                const arg_str = trimSlice(sourceSlice(p, inner_start, inner_end));
                out_qual.appendSlice(id_txt) catch return ParseError.OutOfMemory;
                out_qual.appendByte('(') catch return ParseError.OutOfMemory;
                out_qual.appendSlice(arg_str) catch return ParseError.OutOfMemory;
                out_qual.appendSlice(") ") catch return ParseError.OutOfMemory;
                continue;
            }
            if (std.mem.eql(u8, id_txt, "volatile") or std.mem.eql(u8, id_txt, "allowzero")) {
                const nk = p.peekKindAt(1);
                if (nk == TokenKind.Const or isTypeStartKind(nk)) {
                    * = p.bump()?;
                    out_qual.appendSlice(id_txt) catch return ParseError.OutOfMemory;
                    out_qual.appendByte(' ') catch return ParseError.OutOfMemory;
                    continue;
                }
            }
        }
        break;
    }
    return has_const;
}

pub fn applyPtrQualifiers(p: *Parser, elem_ty: TypeId, qual: []const u8, has_const: bool): ParseError!TypeId {
    if (qual.len == 0) {
        if (has_const) {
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
    let qbuf = OwnedBytes.init(p.alloc);
    qbuf.appendSlice(qual) catch return ParseError.OutOfMemory;
    if (has_const) {
        qbuf.appendSlice("const ") catch return ParseError.OutOfMemory;
    }
    const qref = p.internSlice(qbuf.asSlice())?;
    return p.pool.pushType(TypeNode{
        Aligned: AlignedType{ qual: qref, inner: elem_ty },
    }) catch return ParseError.OutOfMemory;
}

pub fn parsePostfixTypeModifiers(p: *Parser, ty_in: TypeId): ParseError!TypeId {
    let ty = ty_in;
    while (true) {
        if (p.check(TokenKind.Question)) {
            * = p.bump()?;
            const cur = p.pool.getType(ty);
            switch (cur) {
                .Void => {
                    const vty = p.pool.pushType(TypeNode.Void) catch return ParseError.OutOfMemory;
                    ty = p.pool.pushType(TypeNode{ ErrorUnion: vty }) catch return ParseError.OutOfMemory;
                },
                else => {
                    ty = p.pool.pushType(TypeNode{ Optional: ty }) catch return ParseError.OutOfMemory;
                },
            }
        } else if (p.check(TokenKind.Bang)) {
            if (p.checkAt(1, TokenKind.Question)) {
                const cur = p.pool.getType(ty);
                switch (cur) {
                    .CStr => {
                        * = p.bump()?;
                        * = p.bump()?;
                        ty = p.pool.pushType(TypeNode{ Optional: ty }) catch return ParseError.OutOfMemory;
                        continue;
                    },
                    else => {},
                }
            }
            break;
        } else if (p.check(TokenKind.LBracket)) {
            * = p.bump()?;
            if (p.check(TokenKind.RBracket)) {
                * = p.bump()?;
                ty = p.pool.pushType(TypeNode{ Array: ty }) catch return ParseError.OutOfMemory;
            } else if (p.check(TokenKind.IntLiteral)) {
                const tok = p.bump()?;
                * = p.expect(TokenKind.RBracket)?;
                const sz = ArraySize{ Literal: tok.int_val as usize };
                ty = p.pool.pushType(TypeNode{ FixedArray: FixedArrayType{ elem: ty, size: sz } }) catch return ParseError.OutOfMemory;
            } else if (p.check(TokenKind.Ident)) {
                const id = p.parseIdent()?;
                if (p.check(TokenKind.Dot)) {
                    const start = id.span.start;
                    let end = id.span.end;
                    while (p.check(TokenKind.Dot)) {
                        * = p.bump()?;
                        const seg = p.parseMemberIdent()?;
                        end = seg.span.end;
                    }
                    * = p.expect(TokenKind.RBracket)?;
                    const expr_ref = StrRef.fromSource(start, end - start);
                    ty = p.pool.pushType(TypeNode{
                        FixedArray: FixedArrayType{ elem: ty, size: ArraySize{ Expr: expr_ref } },
                    }) catch return ParseError.OutOfMemory;
                } else {
                    * = p.expect(TokenKind.RBracket)?;
                    ty = p.pool.pushType(TypeNode{
                        FixedArray: FixedArrayType{ elem: ty, size: ArraySize{ Ident: id } },
                    }) catch return ParseError.OutOfMemory;
                }
            } else {
                * = p.expect(TokenKind.RBracket)?;
                ty = p.pool.pushType(TypeNode{ Array: ty }) catch return ParseError.OutOfMemory;
            }
        } else {
            break;
        }
    }
    return ty;
}
