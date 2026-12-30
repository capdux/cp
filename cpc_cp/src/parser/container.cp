// cpc_cp/src/parser/container.cp
// Container declarations: class, struct, union, enum, error set, trait, impl, interface,
// nested containers, static blocks, destructors (~init / ~errinit), and container tests.
// Source parity: cpc/src/parser/container.rs.

import std from "std";
import { OwnedBytes, ManagedVec } from "cap:col";
import { Span, NO_NODE } from "../span.cp";
import { Token, TokenKind } from "../token.cp";
import {
    StrRef, IdRange, Ident,
    ClassId, TraitDeclId, ImplDeclId, InterfaceId, EnumDeclId, ErrorSetDeclId,
    ContainerTestId, FuncId, TypeId, ExprId,
    Class, Field, Function, Param, MetaItem, MetaArg, ContainerTest,
    TraitDecl, ImplDecl, Interface, MethodSig,
    EnumDecl, EnumVariant, ErrorSetDecl,
    BlockStmt, Expr, ZigEscapeExpr,
    TypeNode, ResultTypeNode, BorrowTypeNode
} from "../ast.cp";
import { Parser, ParseError } from "./state.cp";
import { parseType, parseGenericParams } from "./types.cp";
import { parseBlock } from "./stmt.cp";
import { parseExpr } from "./expr.cp";
import { parseMetaItems, parseFunction, parseParams } from "./decl.cp";
import {
    trimSlice, sourceSlice, isErrorTypeRhsStart, parseErrorTypeRhs
} from "./primary_util.cp";

// ============================================================================
// Internal Accumulators & Raw Container Member Helpers
// ============================================================================

struct ClassMemberAccum {
    fields: ManagedVec<u32>,
    methods: ManagedVec<u32>,
    extra_zig: ManagedVec<u32>,
    nested_classes: ManagedVec<u32>,
    test_blocks: ManagedVec<u32>,
    is_ref: bool = false,

    pub static fn init(alloc: std.mem.Allocator, is_ref: bool): ClassMemberAccum {
        return ClassMemberAccum{
            fields: ManagedVec<u32>.init(alloc),
            methods: ManagedVec<u32>.init(alloc),
            extra_zig: ManagedVec<u32>.init(alloc),
            nested_classes: ManagedVec<u32>.init(alloc),
            test_blocks: ManagedVec<u32>.init(alloc),
            is_ref: is_ref,
        };
    }

    ~init() {
        _.fields.~init();
        _.methods.~init();
        _.extra_zig.~init();
        _.nested_classes.~init();
        _.test_blocks.~init();
    }
}

fn metaListHasName(p: *Parser, range: IdRange, name: []const u8): bool {
    const mids = p.pool.getIdSlice(range);
    let i: usize = 0;
    while (i < mids.len) : (i += 1) {
        const m = p.pool.getMetaItem(mids[i]);
        if (std.mem.eql(u8, p.pool.identText(p.source, m.name), name)) return true;
    }
    return false;
}

fn appendMetaRange(p: *Parser, base: IdRange, extra: IdRange): ParseError!IdRange {
    if (extra.len == 0) return base;
    if (base.len == 0) return extra;
    let combined = ManagedVec<u32>.init(p.alloc);
    const b_ids = p.pool.getIdSlice(base);
    const e_ids = p.pool.getIdSlice(extra);
    combined.appendSlice(b_ids) catch return ParseError.OutOfMemory;
    combined.appendSlice(e_ids) catch return ParseError.OutOfMemory;
    return p.pool.pushIdList(combined.asSlice()) catch return ParseError.OutOfMemory;
}

fn isFnQualIdent(p: *Parser, offset: usize): bool {
    if (!p.checkAt(offset, TokenKind.Ident)) return false;
    const t = p.tokenText(p.peekAt(offset));
    return std.mem.eql(u8, t, "inline") or std.mem.eql(u8, t, "extern") or std.mem.eql(u8, t, "noinline");
}

fn scanRawMemberDecl(
    p: *Parser,
    is_brace_terminated: bool,
    member_is_export: bool,
    member_has_explicit_pub: bool,
    add_pub_prefix: bool,
): ParseError!u32 {
    const start_idx = p.peekSpan().start;
    let brace_depth: i32 = 0;
    let paren_depth: i32 = 0;
    let bracket_depth: i32 = 0;
    let had_brace = false;
    let end_idx = start_idx;
    while (!p.isAtEnd()) {
        const k = p.peekKind();
        if (k == TokenKind.LBrace) {
            brace_depth += 1;
            had_brace = true;
        } else if (k == TokenKind.RBrace) {
            if (brace_depth == 0) break;
            brace_depth -= 1;
            if (brace_depth == 0 and paren_depth == 0 and bracket_depth == 0 and had_brace) {
                end_idx = (p.bump()?).span.end;
                if (is_brace_terminated) {
                    if (p.check(TokenKind.Semicolon)) {
                        end_idx = (p.bump()?).span.end;
                    }
                    break;
                }
                while (!p.isAtEnd()) {
                    if (p.check(TokenKind.Semicolon)) {
                        end_idx = (p.bump()?).span.end;
                        break;
                    }
                    if (p.check(TokenKind.RBrace)) break;
                    end_idx = (p.bump()?).span.end;
                }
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
        } else if (k == TokenKind.Semicolon) {
            if (brace_depth == 0 and paren_depth == 0 and bracket_depth == 0) {
                end_idx = (p.bump()?).span.end;
                break;
            }
        }
        end_idx = (p.bump()?).span.end;
    }
    const raw_code = trimSlice(sourceSlice(p, start_idx, end_idx));
    let out = OwnedBytes.init(p.alloc);
    if (member_is_export and !is_brace_terminated) {
        if (member_has_explicit_pub) {
            out.appendSlice("pub export ") catch return ParseError.OutOfMemory;
        } else {
            out.appendSlice("export ") catch return ParseError.OutOfMemory;
        }
    } else if (add_pub_prefix and !is_brace_terminated) {
        out.appendSlice("pub ") catch return ParseError.OutOfMemory;
    }
    out.appendSlice(raw_code) catch return ParseError.OutOfMemory;
    const sref = p.internSlice(out.asSlice())?;
    return p.pool.pushStr(sref) catch return ParseError.OutOfMemory;
}

pub fn parseRawZigBlock(p: *Parser): ParseError!ZigEscapeExpr {
    const start = (p.bump()?).span.start;
    const code = p.consumeRawBracedBlock()?;
    const trimmed = trimSlice(p.pool.strSlice(p.source, code));
    const sref = p.internSlice(trimmed)?;
    const end = p.prev_token_end;
    return ZigEscapeExpr{ span: Span.new(start, end), code: sref };
}

pub fn parseContainerTestDecl(p: *Parser): ParseError!ContainerTestId {
    const start_idx = p.peekSpan().start;
    * = p.bump()?;
    if (p.check(TokenKind.StringLiteral) or p.check(TokenKind.Ident)) {
        * = p.bump()?;
        while (p.check(TokenKind.Dot)) {
            * = p.bump()?;
            if (p.check(TokenKind.Ident)) * = p.bump()?;
        }
    }
    const header_end = p.peekSpan().start;
    const header = p.internSlice(trimSlice(sourceSlice(p, start_idx, header_end)))?;
    const body = parseBlock(p)?;
    let end = body.span.end;
    if (p.check(TokenKind.Semicolon)) {
        end = (p.bump()?).span.end;
    }
    return p.pool.pushContainerTest(ContainerTest{
        span: Span.new(start_idx, end),
        header: header,
        body: body,
    }) catch return ParseError.OutOfMemory;
}

// ============================================================================
// Class / Struct / Union Declaration
// ============================================================================

pub fn parseClassOrStruct(
    p: *Parser,
    is_pub: bool,
    is_static_in: bool,
    is_struct_in: bool,
    is_union_in: bool,
    meta_range: IdRange,
    start_span: Span,
): ParseError!ClassId {
    const start = start_span.start;
    let is_ref = false;
    let is_struct = is_struct_in;
    let is_static = is_static_in;
    let is_union = is_union_in;
    let class_meta = ManagedVec<u32>.init(p.alloc);
    while (true) {
        if (p.check(TokenKind.Static)) {
            * = p.bump()?;
            is_static = true;
        } else if (p.check(TokenKind.Ref)) {
            * = p.bump()?;
            is_ref = true;
        } else {
            break;
        }
    }
    if (p.check(TokenKind.Union)) {
        * = p.bump()?;
        is_union = true;
    } else if (p.check(TokenKind.Struct)) {
        const st_span = (p.bump()?).span;
        is_struct = true;
        if (!is_ref) {
            const vsym = p.internSlice("value")?;
            const mid = p.pool.pushMetaItem(MetaItem{
                span: st_span,
                name: Ident.new(st_span, vsym),
                args: IdRange.empty(),
            }) catch return ParseError.OutOfMemory;
            class_meta.push(mid) catch return ParseError.OutOfMemory;
        }
    } else if (p.check(TokenKind.Class)) {
        * = p.bump()?;
    } else if (is_struct and !is_ref) {
        const vsym = p.internSlice("value")?;
        const mid = p.pool.pushMetaItem(MetaItem{
            span: start_span,
            name: Ident.new(start_span, vsym),
            args: IdRange.empty(),
        }) catch return ParseError.OutOfMemory;
        class_meta.push(mid) catch return ParseError.OutOfMemory;
    }
    if (is_union and p.check(TokenKind.LParen)) {
        * = p.bump()?;
        let tag_expr: ExprId = NO_NODE;
        if (p.check(TokenKind.Enum)) {
            const esp = (p.bump()?).span;
            const esym = p.internSlice("enum")?;
            tag_expr = p.pool.pushExpr(Expr{ Ident: Ident.new(esp, esym) }) catch return ParseError.OutOfMemory;
        } else {
            tag_expr = parseExpr(p)?;
        }
        * = p.expect(TokenKind.RParen)?;
        const tsp = p.pool.exprSpan(tag_expr);
        const tsym = p.internSlice("tag")?;
        const aid = p.pool.pushMetaArg(MetaArg{ Positional: tag_expr }) catch return ParseError.OutOfMemory;
        const single: [u32; 1] = [aid];
        const arange = p.pool.pushIdList(&single) catch return ParseError.OutOfMemory;
        const mid = p.pool.pushMetaItem(MetaItem{
            span: tsp,
            name: Ident.new(tsp, tsym),
            args: arange,
        }) catch return ParseError.OutOfMemory;
        class_meta.push(mid) catch return ParseError.OutOfMemory;
    }
    const ident = p.parseIdent()?;
    const generic_params = parseGenericParams(p)?;
    let extends_id: Ident? = null;
    let impl_ids = ManagedVec<u32>.init(p.alloc);
    if (p.check(TokenKind.Extends)) {
        * = p.bump()?;
        const parent = p.parseIdent()?;
        if (is_static) {
            p.emitGeneric("Static class or struct cannot extend another class", parent.span)?;
            return ParseError.SyntaxError;
        }
        if (std.mem.eql(u8, p.pool.identText(p.source, parent), "Agent")) {
            const pid = p.pool.pushIdent(parent) catch return ParseError.OutOfMemory;
            impl_ids.push(pid) catch return ParseError.OutOfMemory;
        } else {
            extends_id = parent;
        }
    }
    if (p.check(TokenKind.Implements)) {
        * = p.bump()?;
        const first_imp = p.parseIdent()?;
        const fid = p.pool.pushIdent(first_imp) catch return ParseError.OutOfMemory;
        impl_ids.push(fid) catch return ParseError.OutOfMemory;
        while (p.check(TokenKind.Comma)) {
            * = p.bump()?;
            const nxt = p.parseIdent()?;
            const nid = p.pool.pushIdent(nxt) catch return ParseError.OutOfMemory;
            impl_ids.push(nid) catch return ParseError.OutOfMemory;
        }
    }
    let acc = ClassMemberAccum.init(p.alloc, is_ref);
    * = p.expect(TokenKind.LBrace)?;
    while (!p.check(TokenKind.RBrace) and !p.isAtEnd()) {
        parseClassMemberItem(p, ident, is_static, false, true, is_union, &acc)?;
    }
    const end = (p.expect(TokenKind.RBrace)?).end;
    const extra_meta_ids = p.pool.getIdSlice(meta_range);
    class_meta.appendSlice(extra_meta_ids) catch return ParseError.OutOfMemory;
    const all_meta = p.pool.pushIdList(class_meta.asSlice()) catch return ParseError.OutOfMemory;
    const fields_range = p.pool.pushIdList(acc.fields.asSlice()) catch return ParseError.OutOfMemory;
    const methods_range = p.pool.pushIdList(acc.methods.asSlice()) catch return ParseError.OutOfMemory;
    const impls_range = p.pool.pushIdList(impl_ids.asSlice()) catch return ParseError.OutOfMemory;
    const extra_zig_range = p.pool.pushIdList(acc.extra_zig.asSlice()) catch return ParseError.OutOfMemory;
    const nested_range = p.pool.pushIdList(acc.nested_classes.asSlice()) catch return ParseError.OutOfMemory;
    const tests_range = p.pool.pushIdList(acc.test_blocks.asSlice()) catch return ParseError.OutOfMemory;
    return p.pool.pushClass(Class{
        span: Span.new(start, end),
        ident: ident,
        fields: fields_range,
        methods: methods_range,
        implements: impls_range,
        extends: extends_id,
        is_ref: acc.is_ref,
        meta: all_meta,
        extra_zig: extra_zig_range,
        is_pub: is_pub,
        is_static: is_static,
        generic_params: generic_params,
        is_union: is_union,
        nested_classes: nested_range,
        test_blocks: tests_range,
    }) catch return ParseError.OutOfMemory;
}

fn parseClassMemberItem(
    p: *Parser,
    owner_ident: Ident,
    is_static_container: bool,
    in_static_block: bool,
    default_member_pub: bool,
    is_union: bool,
    acc: *ClassMemberAccum,
): ParseError!void {
    if (p.check(TokenKind.ZigEscape)) {
        const z = parseRawZigBlock(p)?;
        const sid = p.pool.pushStr(z.code) catch return ParseError.OutOfMemory;
        acc.extra_zig.push(sid) catch return ParseError.OutOfMemory;
        return;
    }
    let meta_range = parseMetaItems(p)?;
    let member_is_pub = default_member_pub;
    let member_is_export = false;
    let member_has_explicit_pub = false;
    let has_pub_or_priv = false;
    while (p.check(TokenKind.Export) or p.check(TokenKind.Pub) or p.check(TokenKind.Private)) {
        has_pub_or_priv = true;
        if (p.check(TokenKind.Export)) {
            member_is_pub = true;
            member_is_export = true;
        } else if (p.check(TokenKind.Pub)) {
            member_is_pub = true;
            member_has_explicit_pub = true;
        } else {
            member_is_pub = false;
            member_is_export = false;
            member_has_explicit_pub = false;
        }
        * = p.bump()?;
    }
    if (p.check(TokenKind.Static) and p.checkAt(1, TokenKind.LBrace)) {
        if (meta_range.len > 0) {
            const first_m = p.pool.getMetaItem(p.pool.getIdSlice(meta_range)[0]);
            p.emitGeneric("Metadata attributes cannot be attached directly to a 'static { ... }' block; place attributes on individual members inside the block", first_m.span)?;
            return ParseError.SyntaxError;
        }
        * = p.bump()?;
        * = p.bump()?;
        const block_default_pub = if (has_pub_or_priv) member_is_pub else default_member_pub;
        while (!p.check(TokenKind.RBrace) and !p.isAtEnd()) {
            parseClassMemberItem(p, owner_ident, is_static_container, true, block_default_pub, is_union, acc)?;
        }
        * = p.expect(TokenKind.RBrace)?;
        if (p.check(TokenKind.Semicolon)) * = p.bump()?;
        return;
    }
    const effective_static = is_static_container or in_static_block;
    let is_field_static = effective_static or metaListHasName(p, meta_range, "tls") or metaListHasName(p, meta_range, "threadlocal");
    if (p.check(TokenKind.Static)) {
        const nk = p.peekKindAt(1);
        const keep_static = nk == TokenKind.Fn or nk == TokenKind.Async or nk == TokenKind.Colon or
            nk == TokenKind.Struct or nk == TokenKind.Union or nk == TokenKind.Class or
            nk == TokenKind.Ref or isFnQualIdent(p, 1);
        if (!keep_static) {
            * = p.bump()?;
            is_field_static = true;
        }
    }
    const pk = p.peekKind();
    const nk = p.peekKindAt(1);
    const is_nested_container = (nk != TokenKind.Colon and (pk == TokenKind.Struct or pk == TokenKind.Union or pk == TokenKind.Class)) or
        ((pk == TokenKind.Static or pk == TokenKind.Ref) and (nk == TokenKind.Struct or nk == TokenKind.Union or nk == TokenKind.Class));
    if (is_nested_container) {
        const nspan = p.peekSpan();
        const nested_id = parseClassOrStruct(p, member_is_pub, false, false, false, meta_range, nspan)?;
        acc.nested_classes.push(nested_id) catch return ParseError.OutOfMemory;
        return;
    }
    const is_test_decl = pk == TokenKind.Ident and std.mem.eql(u8, p.tokenText(p.peek()), "test") and
        (nk == TokenKind.LBrace or nk == TokenKind.StringLiteral or nk == TokenKind.Ident);
    if (is_test_decl) {
        const tid = parseContainerTestDecl(p)?;
        acc.test_blocks.push(tid) catch return ParseError.OutOfMemory;
        return;
    }
    const is_comptime_block = pk == TokenKind.Ident and std.mem.eql(u8, p.tokenText(p.peek()), "comptime") and nk == TokenKind.LBrace;
    const is_usingns = pk == TokenKind.Ident and std.mem.eql(u8, p.tokenText(p.peek()), "usingnamespace");
    if (nk != TokenKind.Colon and (
        pk == TokenKind.Const or pk == TokenKind.Var or (member_is_export and pk == TokenKind.Let) or
        pk == TokenKind.ThreadLocal or pk == TokenKind.TypeKw or pk == TokenKind.Enum or
        pk == TokenKind.Interface or pk == TokenKind.Trait or is_comptime_block or is_usingns
    )) {
        const add_pub = member_is_pub and (has_pub_or_priv or in_static_block);
        const sid = scanRawMemberDecl(p, is_comptime_block, member_is_export, member_has_explicit_pub, add_pub)?;
        acc.extra_zig.push(sid) catch return ParseError.OutOfMemory;
        return;
    }
    if (p.check(TokenKind.Let)) * = p.bump()?;
    if (p.check(TokenKind.Tilde)) {
        parseDestructorMember(p, owner_ident, effective_static, in_static_block, meta_range, acc)?;
        return;
    }
    const is_method = pk == TokenKind.Fn or pk == TokenKind.Async or
        (pk == TokenKind.Static and (nk == TokenKind.Fn or nk == TokenKind.Async or isFnQualIdent(p, 1))) or
        (isFnQualIdent(p, 0) and (nk == TokenKind.Fn or nk == TokenKind.Async or nk == TokenKind.Static or nk == TokenKind.Unsafe));
    if (is_method) {
        const m_span = p.peekSpan();
        const mid = parseFunction(p, member_is_pub, false, false, false, IdRange.empty(), m_span)?;
        let method = p.pool.getFunc(mid);
        if (effective_static) {
            const pids = p.pool.getIdSlice(method.params);
            if (pids.len > 0) {
                const first_p = p.pool.getParam(pids[0]);
                const ftxt = p.pool.identText(p.source, first_p.ident);
                if (std.mem.eql(u8, ftxt, "this") or std.mem.eql(u8, ftxt, "_")) {
                    p.emitGeneric("Static class/struct/block cannot declare instance method with receiver 'this' or '_'", first_p.span)?;
                    return ParseError.SyntaxError;
                }
            }
            const mtxt = p.pool.identText(p.source, method.ident);
            if (std.mem.eql(u8, mtxt, "init") or std.mem.eql(u8, mtxt, "release")) {
                p.emitGeneric("Static class/struct/block cannot declare instance lifecycle method 'init' or 'release'", method.span)?;
                return ParseError.SyntaxError;
            }
            method.is_static = true;
        }
        method.meta = appendMetaRange(p, method.meta, meta_range)?;
        const is_extern_fn = metaListHasName(p, method.meta, "extern");
        const is_c_fn = metaListHasName(p, method.meta, "c");
        let has_explicit_recv = false;
        const pids = p.pool.getIdSlice(method.params);
        if (pids.len > 0) {
            const fp = p.pool.getParam(pids[0]);
            const ftxt = p.pool.identText(p.source, fp.ident);
            if (std.mem.eql(u8, ftxt, "this") or std.mem.eql(u8, ftxt, "self")) {
                has_explicit_recv = true;
            } else if (std.mem.eql(u8, ftxt, "_")) {
                const fty = p.pool.getType(fp.ty);
                switch (fty) {
                    .Auto => { has_explicit_recv = true; },
                    .Any => { has_explicit_recv = true; },
                    .Ref rid => {
                        if (method.body.body.len > 0) {
                            const rtxt = p.pool.identText(p.source, rid);
                            const otxt = p.pool.identText(p.source, owner_ident);
                            if (std.mem.eql(u8, rtxt, otxt) or std.mem.eql(u8, rtxt, "This") or std.mem.eql(u8, rtxt, "Self") or std.mem.eql(u8, rtxt, "@This()")) {
                                has_explicit_recv = true;
                            }
                        }
                    },
                    else => {},
                }
            }
        }
        if (is_extern_fn or (is_c_fn and !has_explicit_recv)) {
            method.is_static = true;
        }
        method.is_pub = member_is_pub;
        p.pool.funcs.items[mid as usize] = method;
        acc.methods.push(mid) catch return ParseError.OutOfMemory;
        return;
    }
    const f_ident = p.parseMemberIdent()?;
    let ty: TypeId = NO_NODE;
    if (is_union and (p.check(TokenKind.Comma) or p.check(TokenKind.RBrace) or p.check(TokenKind.Semicolon))) {
        ty = p.pool.pushType(TypeNode.Void) catch return ParseError.OutOfMemory;
    } else {
        * = p.expect(TokenKind.Colon)?;
        ty = parseType(p)?;
    }
    const ty_node = p.pool.getType(ty);
    switch (ty_node) {
        .BorrowType => { acc.is_ref = true; },
        else => {},
    }
    if (p.check(TokenKind.Ident) and std.mem.eql(u8, p.tokenText(p.peek()), "align") and p.checkAt(1, TokenKind.LParen)) {
        const align_id = p.parseIdent()?;
        * = p.expect(TokenKind.LParen)?;
        const align_expr = parseExpr(p)?;
        const end_span = p.expect(TokenKind.RParen)?;
        const aid = p.pool.pushMetaArg(MetaArg{ Positional: align_expr }) catch return ParseError.OutOfMemory;
        const single_a: [u32; 1] = [aid];
        const arange = p.pool.pushIdList(&single_a) catch return ParseError.OutOfMemory;
        const m_id = p.pool.pushMetaItem(MetaItem{
            span: Span.new(align_id.span.start, end_span.end),
            name: align_id,
            args: arange,
        }) catch return ParseError.OutOfMemory;
        const single_m: [u32; 1] = [m_id];
        const mrange = p.pool.pushIdList(&single_m) catch return ParseError.OutOfMemory;
        meta_range = appendMetaRange(p, meta_range, mrange)?;
    }
    let default_expr: ExprId = NO_NODE;
    if (p.check(TokenKind.Assign)) {
        * = p.bump()?;
        default_expr = parseExpr(p)?;
    }
    if (p.check(TokenKind.Comma) or p.check(TokenKind.Semicolon)) {
        * = p.bump()?;
    }
    const fid = p.pool.pushField(Field{
        span: f_ident.span,
        ident: f_ident,
        ty: ty,
        meta: meta_range,
        default_expr: default_expr,
        is_pub: member_is_pub,
        is_static: is_field_static,
    }) catch return ParseError.OutOfMemory;
    acc.fields.push(fid) catch return ParseError.OutOfMemory;
}

fn parseDestructorMember(
    p: *Parser,
    owner_ident: Ident,
    effective_static: bool,
    in_static_block: bool,
    meta_range: IdRange,
    acc: *ClassMemberAccum,
): ParseError!void {
    const tilde_span = (p.bump()?).span;
    const dtor_ident = p.parseIdent()?;
    const dtxt = p.pool.identText(p.source, dtor_ident);
    let dtor_sym: []const u8 = "";
    if (std.mem.eql(u8, dtxt, "init")) {
        dtor_sym = "__cp_deinit";
    } else if (std.mem.eql(u8, dtxt, "errinit")) {
        dtor_sym = "__cp_errdeinit";
    } else {
        p.pushDiag(
            "E0101",
            "CP Syntax Error: destructor must be named '~init()' or '~errinit()'",
            dtor_ident.span,
            "CP uses '~init()' (unconditional destructor) and '~errinit()' (error-path destructor) to avoid collisions with business method names.",
            "declare the destructor as '~init() { ... }' or '~errinit() { ... }'.",
            "rename destructor to '~init' or '~errinit'",
        )?;
        return ParseError.SyntaxError;
    }
    if (effective_static) {
        const msg = if (in_static_block) "Static block cannot declare destructor" else "Static class or struct cannot declare destructor";
        p.emitGeneric(msg, tilde_span)?;
        return ParseError.SyntaxError;
    }
    let i: usize = 0;
    while (i < acc.methods.len) : (i += 1) {
        const m = p.pool.getFunc(acc.methods.items[i]);
        if (std.mem.eql(u8, p.pool.identText(p.source, m.ident), dtor_sym)) {
            p.emitGeneric("Duplicate destructor in container", tilde_span)?;
            return ParseError.SyntaxError;
        }
    }
    * = p.expect(TokenKind.LParen)?;
    if (!p.check(TokenKind.RParen)) {
        p.pushDiag(
            "E0101",
            "CP Syntax Error: destructor takes no parameters.",
            p.peekSpan(),
            "destructor implicitly receives mutable exclusive access to '_' and cannot accept explicit parameters.",
            "remove all parameters from '~init()' or '~errinit()'.",
            "~init() { ... }",
        )?;
        return ParseError.SyntaxError;
    }
    * = p.expect(TokenKind.RParen)?;
    if (p.check(TokenKind.Colon) or p.check(TokenKind.Arrow)) {
        p.pushDiag(
            "E0101",
            "CP Syntax Error: destructor cannot declare a return type.",
            p.peekSpan(),
            "destructors always return void and cannot fail.",
            "remove the return type annotation from '~init()' or '~errinit()'.",
            "~init() { ... }",
        )?;
        return ParseError.SyntaxError;
    }
    const body = parseBlock(p)?;
    const end_pos = body.span.end;
    const recv_sym = p.internSlice("_")?;
    const owner_ty = p.pool.pushType(TypeNode{ Ref: owner_ident }) catch return ParseError.OutOfMemory;
    const borrow_ty = p.pool.pushType(TypeNode{
        BorrowType: BorrowTypeNode{ inner: owner_ty, is_mut: true, lifetimes: IdRange.empty() },
    }) catch return ParseError.OutOfMemory;
    const recv_pid = p.pool.pushParam(Param{
        span: tilde_span,
        ident: Ident.new(tilde_span, recv_sym),
        ty: borrow_ty,
        is_comptime: false,
        is_noalias: false,
        is_mut: true,
        is_move: false,
        meta: IdRange.empty(),
        default_expr: NO_NODE,
    }) catch return ParseError.OutOfMemory;
    const single_p: [u32; 1] = [recv_pid];
    const prange = p.pool.pushIdList(&single_p) catch return ParseError.OutOfMemory;
    const dsym = p.internSlice(dtor_sym)?;
    const fid = p.pool.pushFunc(Function{
        span: Span.new(tilde_span.start, end_pos),
        ident: Ident.new(Span.new(tilde_span.start, dtor_ident.span.end), dsym),
        generic_params: IdRange.empty(),
        params: prange,
        return_type: NO_NODE,
        body: body,
        is_async: false,
        is_static: false,
        is_unsafe: false,
        meta: meta_range,
        is_pub: true,
    }) catch return ParseError.OutOfMemory;
    acc.methods.push(fid) catch return ParseError.OutOfMemory;
}

// ============================================================================
// Trait, Impl, Interface Declarations
// ============================================================================

pub fn parseTraitDecl(p: *Parser, is_pub: bool, start_span: Span): ParseError!TraitDeclId {
    * = is_pub;
    let start = start_span.start;
    if (p.check(TokenKind.Trait)) {
        start = (p.bump()?).span.start;
    }
    const ident = p.parseIdent()?;
    const generic_params = parseGenericParams(p)?;
    * = p.expect(TokenKind.LBrace)?;
    let methods = ManagedVec<u32>.init(p.alloc);
    while (!p.check(TokenKind.RBrace) and !p.isAtEnd()) {
        const m_start = p.peekSpan().start;
        let is_unsafe = false;
        let is_static = false;
        while (true) {
            if (p.check(TokenKind.Pub)) {
                * = p.bump()?;
            } else if (p.check(TokenKind.Static)) {
                * = p.bump()?;
                is_static = true;
            } else if (p.check(TokenKind.Unsafe)) {
                * = p.bump()?;
                is_unsafe = true;
            } else {
                break;
            }
        }
        * = p.expect(TokenKind.Fn)?;
        const m_ident = p.parseIdent()?;
        const m_generics = parseGenericParams(p)?;
        const m_params = parseParams(p)?;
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
        }
        let default_body: BlockStmt? = null;
        if (p.check(TokenKind.LBrace)) {
            default_body = parseBlock(p)?;
        } else {
            * = p.expect(TokenKind.Semicolon)?;
        }
        const msid = p.pool.pushMethodSig(MethodSig{
            span: Span.new(m_start, p.peekSpan().start),
            ident: m_ident,
            generic_params: m_generics,
            params: m_params,
            return_type: ret_ty,
            default_body: default_body,
            is_unsafe: is_unsafe,
            is_static: is_static,
        }) catch return ParseError.OutOfMemory;
        methods.push(msid) catch return ParseError.OutOfMemory;
    }
    const end = (p.expect(TokenKind.RBrace)?).end;
    const mrange = p.pool.pushIdList(methods.asSlice()) catch return ParseError.OutOfMemory;
    return p.pool.pushTrait(TraitDecl{
        span: Span.new(start, end),
        ident: ident,
        generic_params: generic_params,
        methods: mrange,
        meta: IdRange.empty(),
    }) catch return ParseError.OutOfMemory;
}

pub fn parseImplDecl(p: *Parser, start_span: Span): ParseError!ImplDeclId {
    let start = start_span.start;
    if (p.check(TokenKind.Impl)) {
        start = (p.bump()?).span.start;
    }
    const generic_params = parseGenericParams(p)?;
    const trait_name = p.parseIdent()?;
    let trait_type_args = ManagedVec<u32>.init(p.alloc);
    if (p.check(TokenKind.Less)) {
        * = p.bump()?;
        while (!p.check(TokenKind.Greater) and !p.isAtEnd()) {
            const ta = parseType(p)?;
            trait_type_args.push(ta) catch return ParseError.OutOfMemory;
            if (p.check(TokenKind.Comma)) {
                * = p.bump()?;
            } else {
                break;
            }
        }
        * = p.expect(TokenKind.Greater)?;
    }
    * = p.expect(TokenKind.For)?;
    const target_name = p.parseIdent()?;
    if (p.check(TokenKind.Less)) {
        * = parseGenericParams(p)?;
    }
    * = p.expect(TokenKind.LBrace)?;
    let methods = ManagedVec<u32>.init(p.alloc);
    while (!p.check(TokenKind.RBrace) and !p.isAtEnd()) {
        const m_meta = parseMetaItems(p)?;
        const m_span = p.peekSpan();
        const mid = parseFunction(p, false, false, false, false, m_meta, m_span)?;
        methods.push(mid) catch return ParseError.OutOfMemory;
    }
    const end = (p.expect(TokenKind.RBrace)?).end;
    const tta_range = p.pool.pushIdList(trait_type_args.asSlice()) catch return ParseError.OutOfMemory;
    const mrange = p.pool.pushIdList(methods.asSlice()) catch return ParseError.OutOfMemory;
    return p.pool.pushImpl(ImplDecl{
        span: Span.new(start, end),
        generic_params: generic_params,
        trait_name: trait_name,
        trait_type_args: tta_range,
        target_name: target_name,
        methods: mrange,
        meta: IdRange.empty(),
    }) catch return ParseError.OutOfMemory;
}

pub fn parseInterfaceDecl(p: *Parser, is_pub: bool, start_span: Span): ParseError!InterfaceId {
    * = is_pub;
    let kw_span = start_span;
    if (p.check(TokenKind.Interface)) {
        const tok = p.bump()?;
        kw_span = tok.span;
    }
    p.emitUnexpected(TokenKind.Interface, kw_span)?;
    return ParseError.SyntaxError;
}

// ============================================================================
// Enum & Error Set Declarations
// ============================================================================

pub fn parseEnumDecl(p: *Parser, is_pub: bool, meta_range: IdRange, start_span: Span): ParseError!EnumDeclId {
    * = is_pub;
    let start = start_span.start;
    if (p.check(TokenKind.Enum)) {
        start = (p.bump()?).span.start;
    }
    const ident = p.parseIdent()?;
    let tag_type: TypeId = NO_NODE;
    if (p.check(TokenKind.Colon)) {
        * = p.bump()?;
        tag_type = parseType(p)?;
    } else if (p.check(TokenKind.LParen)) {
        * = p.bump()?;
        tag_type = parseType(p)?;
        * = p.expect(TokenKind.RParen)?;
    }
    * = p.expect(TokenKind.LBrace)?;
    let variants = ManagedVec<u32>.init(p.alloc);
    let methods = ManagedVec<u32>.init(p.alloc);
    let extra_zig = ManagedVec<u32>.init(p.alloc);
    let test_blocks = ManagedVec<u32>.init(p.alloc);
    while (!p.check(TokenKind.RBrace) and !p.isAtEnd()) {
        if (p.check(TokenKind.ZigEscape)) {
            const z = parseRawZigBlock(p)?;
            const sid = p.pool.pushStr(z.code) catch return ParseError.OutOfMemory;
            extra_zig.push(sid) catch return ParseError.OutOfMemory;
            continue;
        }
        const m_meta = parseMetaItems(p)?;
        let method_is_pub = true;
        let method_is_export = false;
        let method_has_explicit_pub = false;
        while (p.check(TokenKind.Export) or p.check(TokenKind.Pub) or p.check(TokenKind.Private)) {
            if (p.check(TokenKind.Export)) {
                method_is_pub = true;
                method_is_export = true;
            } else if (p.check(TokenKind.Pub)) {
                method_is_pub = true;
                method_has_explicit_pub = true;
            } else {
                method_is_pub = false;
                method_is_export = false;
                method_has_explicit_pub = false;
            }
            * = p.bump()?;
        }
        const pk = p.peekKind();
        const nk = p.peekKindAt(1);
        const is_test_decl = pk == TokenKind.Ident and std.mem.eql(u8, p.tokenText(p.peek()), "test") and
            (nk == TokenKind.LBrace or nk == TokenKind.StringLiteral or nk == TokenKind.Ident);
        if (is_test_decl) {
            const tid = parseContainerTestDecl(p)?;
            test_blocks.push(tid) catch return ParseError.OutOfMemory;
            continue;
        }
        const is_comptime_block = pk == TokenKind.Ident and std.mem.eql(u8, p.tokenText(p.peek()), "comptime") and nk == TokenKind.LBrace;
        const is_usingns = pk == TokenKind.Ident and std.mem.eql(u8, p.tokenText(p.peek()), "usingnamespace");
        if (nk != TokenKind.Colon and (
            pk == TokenKind.Const or pk == TokenKind.Var or (method_is_export and pk == TokenKind.Let) or
            pk == TokenKind.ThreadLocal or pk == TokenKind.TypeKw or pk == TokenKind.Union or
            pk == TokenKind.Struct or pk == TokenKind.Enum or pk == TokenKind.Class or
            pk == TokenKind.Interface or pk == TokenKind.Trait or is_comptime_block or is_usingns
        )) {
            const sid = scanRawMemberDecl(p, is_comptime_block, method_is_export, method_has_explicit_pub, method_is_pub)?;
            extra_zig.push(sid) catch return ParseError.OutOfMemory;
            continue;
        }
        if (pk == TokenKind.Static and nk == TokenKind.LBrace) {
            if (m_meta.len > 0) {
                const first_m = p.pool.getMetaItem(p.pool.getIdSlice(m_meta)[0]);
                p.emitGeneric("Metadata attributes cannot be attached directly to a 'static { ... }' block", first_m.span)?;
                return ParseError.SyntaxError;
            }
            * = p.bump()?;
            * = p.bump()?;
            while (!p.check(TokenKind.RBrace) and !p.isAtEnd()) {
                const inner_meta = parseMetaItems(p)?;
                let inner_pub = method_is_pub;
                while (p.check(TokenKind.Export) or p.check(TokenKind.Pub) or p.check(TokenKind.Private)) {
                    if (p.check(TokenKind.Export) or p.check(TokenKind.Pub)) {
                        inner_pub = true;
                    } else {
                        inner_pub = false;
                    }
                    * = p.bump()?;
                }
                const fspan = p.peekSpan();
                const mid = parseFunction(p, inner_pub, false, true, false, IdRange.empty(), fspan)?;
                let m = p.pool.getFunc(mid);
                const pids = p.pool.getIdSlice(m.params);
                if (pids.len > 0) {
                    const fp = p.pool.getParam(pids[0]);
                    const ftxt = p.pool.identText(p.source, fp.ident);
                    if (std.mem.eql(u8, ftxt, "this") or std.mem.eql(u8, ftxt, "_")) {
                        p.emitGeneric("Static block in enum cannot declare instance method with receiver 'this' or '_'", fp.span)?;
                        return ParseError.SyntaxError;
                    }
                }
                m.is_static = true;
                m.meta = appendMetaRange(p, m.meta, inner_meta)?;
                if (inner_pub) m.is_pub = true;
                p.pool.funcs.items[mid as usize] = m;
                methods.push(mid) catch return ParseError.OutOfMemory;
            }
            * = p.expect(TokenKind.RBrace)?;
            if (p.check(TokenKind.Semicolon)) * = p.bump()?;
            continue;
        }
        const is_method = pk == TokenKind.Fn or pk == TokenKind.Async or pk == TokenKind.Static or pk == TokenKind.Unsafe or
            (isFnQualIdent(p, 0) and (nk == TokenKind.Fn or nk == TokenKind.Async or nk == TokenKind.Static or nk == TokenKind.Unsafe));
        if (is_method) {
            const fspan = p.peekSpan();
            const mid = parseFunction(p, method_is_pub, false, false, false, IdRange.empty(), fspan)?;
            let m = p.pool.getFunc(mid);
            m.meta = appendMetaRange(p, m.meta, m_meta)?;
            const is_extern_fn = metaListHasName(p, m.meta, "extern");
            const is_c_fn = metaListHasName(p, m.meta, "c");
            let has_explicit_recv = false;
            const pids = p.pool.getIdSlice(m.params);
            if (pids.len > 0) {
                const fp = p.pool.getParam(pids[0]);
                const ftxt = p.pool.identText(p.source, fp.ident);
                if (std.mem.eql(u8, ftxt, "this") or std.mem.eql(u8, ftxt, "self")) {
                    has_explicit_recv = true;
                } else if (std.mem.eql(u8, ftxt, "_")) {
                    const fty = p.pool.getType(fp.ty);
                    switch (fty) {
                        .Auto => { has_explicit_recv = true; },
                        .Any => { has_explicit_recv = true; },
                        else => {},
                    }
                }
            }
            if (is_extern_fn or (is_c_fn and !has_explicit_recv)) {
                m.is_static = true;
            }
            if (method_is_pub) m.is_pub = true;
            p.pool.funcs.items[mid as usize] = m;
            methods.push(mid) catch return ParseError.OutOfMemory;
            continue;
        }
        const v_ident = p.parseMemberIdent()?;
        let fields: IdRange? = null;
        let tuple_type: TypeId = NO_NODE;
        let from_err: Ident? = null;
        if (p.check(TokenKind.Colon)) {
            * = p.bump()?;
            if (p.check(TokenKind.LBrace)) {
                * = p.bump()?;
                let f_list = ManagedVec<u32>.init(p.alloc);
                while (!p.check(TokenKind.RBrace) and !p.isAtEnd()) {
                    const f_id = p.parseMemberIdent()?;
                    * = p.expect(TokenKind.Colon)?;
                    const f_ty = parseType(p)?;
                    const fid = p.pool.pushField(Field{
                        span: f_id.span,
                        ident: f_id,
                        ty: f_ty,
                        meta: IdRange.empty(),
                        default_expr: NO_NODE,
                        is_pub: true,
                        is_static: false,
                    }) catch return ParseError.OutOfMemory;
                    f_list.push(fid) catch return ParseError.OutOfMemory;
                    if (p.check(TokenKind.Comma)) * = p.bump()?;
                }
                * = p.expect(TokenKind.RBrace)?;
                fields = p.pool.pushIdList(f_list.asSlice()) catch return ParseError.OutOfMemory;
            } else {
                tuple_type = parseType(p)?;
            }
        } else if (p.check(TokenKind.LParen)) {
            * = p.bump()?;
            tuple_type = parseType(p)?;
            * = p.expect(TokenKind.RParen)?;
        } else if (p.check(TokenKind.LBrace)) {
            * = p.bump()?;
            let f_list = ManagedVec<u32>.init(p.alloc);
            while (!p.check(TokenKind.RBrace) and !p.isAtEnd()) {
                const f_id = p.parseMemberIdent()?;
                * = p.expect(TokenKind.Colon)?;
                const f_ty = parseType(p)?;
                const fid = p.pool.pushField(Field{
                    span: f_id.span,
                    ident: f_id,
                    ty: f_ty,
                    meta: IdRange.empty(),
                    default_expr: NO_NODE,
                    is_pub: true,
                    is_static: false,
                }) catch return ParseError.OutOfMemory;
                f_list.push(fid) catch return ParseError.OutOfMemory;
                if (p.check(TokenKind.Comma)) * = p.bump()?;
            }
            * = p.expect(TokenKind.RBrace)?;
            fields = p.pool.pushIdList(f_list.asSlice()) catch return ParseError.OutOfMemory;
        }
        if (p.check(TokenKind.From)) {
            * = p.bump()?;
            from_err = p.parseIdent()?;
        }
        let value: ExprId = NO_NODE;
        if (p.check(TokenKind.Assign)) {
            * = p.bump()?;
            value = parseExpr(p)?;
        }
        const vid = p.pool.pushEnumVariant(EnumVariant{
            span: v_ident.span,
            ident: v_ident,
            fields: fields,
            value: value,
            tuple_type: tuple_type,
            from_err: from_err,
            meta: m_meta,
        }) catch return ParseError.OutOfMemory;
        variants.push(vid) catch return ParseError.OutOfMemory;
        if (p.check(TokenKind.Comma) or p.check(TokenKind.Semicolon)) {
            * = p.bump()?;
        }
    }
    const end = (p.expect(TokenKind.RBrace)?).end;
    const vrange = p.pool.pushIdList(variants.asSlice()) catch return ParseError.OutOfMemory;
    const mrange = p.pool.pushIdList(methods.asSlice()) catch return ParseError.OutOfMemory;
    const zrange = p.pool.pushIdList(extra_zig.asSlice()) catch return ParseError.OutOfMemory;
    const trange = p.pool.pushIdList(test_blocks.asSlice()) catch return ParseError.OutOfMemory;
    return p.pool.pushEnum(EnumDecl{
        span: Span.new(start, end),
        ident: ident,
        variants: vrange,
        meta: meta_range,
        methods: mrange,
        tag_type: tag_type,
        extra_zig: zrange,
        test_blocks: trange,
    }) catch return ParseError.OutOfMemory;
}

pub fn parseErrorSetDecl(p: *Parser, start_span: Span): ParseError!ErrorSetDeclId {
    let start = start_span.start;
    if (p.check(TokenKind.ErrorKw)) {
        start = (p.bump()?).span.start;
    }
    const ident = p.parseIdent()?;
    * = p.expect(TokenKind.LBrace)?;
    let variants = ManagedVec<u32>.init(p.alloc);
    while (!p.check(TokenKind.RBrace) and !p.isAtEnd()) {
        const vid = p.parseIdent()?;
        const idx = p.pool.pushIdent(vid) catch return ParseError.OutOfMemory;
        variants.push(idx) catch return ParseError.OutOfMemory;
        if (p.check(TokenKind.Comma)) * = p.bump()?;
    }
    const end = (p.expect(TokenKind.RBrace)?).end;
    let unions = ManagedVec<u32>.init(p.alloc);
    while (p.check(TokenKind.PipePipe) or p.check(TokenKind.Pipe)) {
        * = p.bump()?;
        const first = p.parseIdent()?;
        let ubuf = OwnedBytes.init(p.alloc);
        ubuf.appendSlice(p.pool.identText(p.source, first)) catch return ParseError.OutOfMemory;
        while (p.check(TokenKind.Dot)) {
            * = p.bump()?;
            const nxt = p.parseMemberIdent()?;
            ubuf.appendByte('.') catch return ParseError.OutOfMemory;
            ubuf.appendSlice(p.pool.identText(p.source, nxt)) catch return ParseError.OutOfMemory;
        }
        const uref = p.internSlice(ubuf.asSlice())?;
        const sid = p.pool.pushStr(uref) catch return ParseError.OutOfMemory;
        unions.push(sid) catch return ParseError.OutOfMemory;
    }
    if (p.check(TokenKind.Semicolon)) * = p.bump()?;
    const vrange = p.pool.pushIdList(variants.asSlice()) catch return ParseError.OutOfMemory;
    const urange = p.pool.pushIdList(unions.asSlice()) catch return ParseError.OutOfMemory;
    return p.pool.pushErrorSet(ErrorSetDecl{
        span: Span.new(start, end),
        ident: ident,
        variants: vrange,
        unions: urange,
    }) catch return ParseError.OutOfMemory;
}
