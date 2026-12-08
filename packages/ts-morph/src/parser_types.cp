// TypeScript TypeNode & JSDoc parser and shared ParserCursor primitives.
import { isSpace } from "cap:ascii";
import {
    SyntaxKind, ModifierFlags, NodeFlags, modifierFlagFromKind,
    isIdentifierOrKeyword, isKeywordTypeKind,
} from "./syntax_kind.cp";
import { Token, CommentRange } from "./scanner.cp";
import { AstTree, AstNode, NodeId, NO_NODE, ParseDiagnostic } from "./ast_node.cp";
const std = @import("std");

/// Shared token cursor and AST node builder state used by Parser and TypeParser.
pub struct ParserCursor {
    alloc: std.mem.Allocator,
    tree: *AstTree,
    tokens: []const Token,
    idx: usize = 0,
    depth: usize = 0,

    pub fn peek(): Token {
        if (_.idx >= _.tokens.len) {
            return Token{
                kind: .EndOfFileToken,
                full_start: _.tree.source_text.len,
                start: _.tree.source_text.len,
                end: _.tree.source_text.len,
            };
        }
        return _.tokens[_.idx];
    }

    pub fn peekAt(offset: usize): Token {
        const pos = _.idx + offset;
        if (pos >= _.tokens.len) {
            return Token{
                kind: .EndOfFileToken,
                full_start: _.tree.source_text.len,
                start: _.tree.source_text.len,
                end: _.tree.source_text.len,
            };
        }
        return _.tokens[pos];
    }

    pub fn kind(): SyntaxKind {
        return _.peek().kind;
    }

    pub fn isEof(): bool {
        return _.kind() == .EndOfFileToken;
    }

    pub fn advance(*_): Token {
        const tok = _.peek();
        if (_.idx + 1 < _.tokens.len) {
            _.idx += 1;
        }
        return tok;
    }

    pub fn prevEnd(): usize {
        if (_.idx == 0) return 0;
        return _.tokens[_.idx - 1].end;
    }

    pub fn eat(*_, k: SyntaxKind): bool {
        if (_.kind() == k) {
            * = _.advance();
            return true;
        }
        return false;
    }

    pub fn expect(*_, k: SyntaxKind, msg: string): !void {
        if (_.kind() == k) {
            * = _.advance();
            return;
        }
        try _.addDiagnostic(msg);
    }

    pub fn eatSemicolon(*_) {
        if (_.kind() == .SemicolonToken) {
            * = _.advance();
        }
    }

    pub fn addDiagnostic(*_, msg: string): !void {
        const tok = _.peek();
        try _.tree.diagnostics.append(_.alloc, ParseDiagnostic{
            pos: tok.start,
            length: if (tok.end > tok.start) (tok.end - tok.start) else 1,
            line: @intCast(tok.line),
            column: @intCast(tok.column),
            code: 1005,
            message: msg,
        });
    }

    pub fn makeTokenNode(*_, tok: Token): NodeId! {
        return try _.tree.addNode(AstNode{
            kind: tok.kind,
            full_start: tok.full_start,
            start: tok.start,
            end: tok.end,
        });
    }

    pub fn parseIdentifierNode(*_): NodeId! {
        const tok = _.advance();
        return try _.tree.addNode(AstNode{
            kind: if (tok.kind == .PrivateIdentifier) .PrivateIdentifier else .Identifier,
            full_start: tok.full_start,
            start: tok.start,
            end: tok.end,
        });
    }

    pub fn skipBalancedTokens(start_idx: usize, open_k: SyntaxKind, close_k: SyntaxKind): usize {
        let i = start_idx;
        let d: usize = 0;
        while (i < _.tokens.len) {
            if (_.tokens[i].kind == open_k) {
                d += 1;
            } else if (_.tokens[i].kind == close_k) {
                if (d > 0) d -= 1;
                i += 1;
                if (d == 0) return i;
                continue;
            }
            i += 1;
        }
        return i;
    }
}

/// Parse `<T extends U = V, ...>` type parameter list.
pub fn parseTypeParameters(c: *ParserCursor, out: *std.ArrayListUnmanaged(NodeId)): !void {
    if (c.kind() != .LessThanToken) return;
    * = c.advance();
    while (!c.isEof() and c.kind() != .GreaterThanToken) {
        const tp_tok = c.peek();
        let tp_mods: u32 = ModifierFlags.None;
        while (c.kind() == .ConstKeyword or c.kind() == .InKeyword or c.kind() == .OutKeyword) {
            tp_mods |= modifierFlagFromKind(c.kind());
            * = c.advance();
        }
        const name_id = try c.parseIdentifierNode();
        let constraint_id: NodeId = NO_NODE;
        let default_id: NodeId = NO_NODE;
        let kids = std.ArrayListUnmanaged(NodeId).empty;
        defer kids.deinit(c.alloc);
        try kids.append(c.alloc, name_id);
        if (c.eat(.ExtendsKeyword)) {
            constraint_id = try parseTypeNode(c);
            if (constraint_id != NO_NODE) try kids.append(c.alloc, constraint_id);
        }
        if (c.eat(.EqualsToken)) {
            default_id = try parseTypeNode(c);
            if (default_id != NO_NODE) try kids.append(c.alloc, default_id);
        }
        const tp_id = try c.tree.addNode(AstNode{
            kind: .TypeParameter,
            full_start: tp_tok.full_start,
            start: tp_tok.start,
            end: c.prevEnd(),
            modifier_flags: tp_mods,
            name_node: name_id,
            type_node: constraint_id,
            extra_node: default_id,
        });
        try c.tree.setChildren(tp_id, kids.items);
        try out.append(c.alloc, tp_id);
        if (!c.eat(.CommaToken)) break;
    }
    * = c.eat(.GreaterThanToken);
}

/// Parse a TypeScript TypeNode (conditional, union, intersection, array, indexed access, tuple, literal, function, reference).
pub fn parseTypeNode(c: *ParserCursor): NodeId! {
    if (c.depth > 128) return NO_NODE;
    c.depth += 1;
    defer c.depth -= 1;

    let ty = try parseUnionType(c);
    if (ty == NO_NODE) return NO_NODE;

    if (c.kind() == .ExtendsKeyword) {
        * = c.advance();
        const ext_ty = try parseUnionType(c);
        * = c.eat(.QuestionToken);
        const true_ty = try parseTypeNode(c);
        * = c.eat(.ColonToken);
        const false_ty = try parseTypeNode(c);
        const tn = c.tree.nodes.items[ty];
        const cid = try c.tree.addNode(AstNode{
            kind: .ConditionalType,
            full_start: tn.full_start,
            start: tn.start,
            end: c.prevEnd(),
            aux_node: ty,
            extra_node: ext_ty,
        });
        let ck = std.ArrayListUnmanaged(NodeId).empty;
        defer ck.deinit(c.alloc);
        try ck.append(c.alloc, ty);
        if (ext_ty != NO_NODE) try ck.append(c.alloc, ext_ty);
        if (true_ty != NO_NODE) try ck.append(c.alloc, true_ty);
        if (false_ty != NO_NODE) try ck.append(c.alloc, false_ty);
        try c.tree.setChildren(cid, ck.items);
        return cid;
    }
    return ty;
}

fn parseUnionType(c: *ParserCursor): NodeId! {
    * = c.eat(.BarToken);
    * = c.eat(.AmpersandToken);
    let first = try parseIntersectionType(c);
    if (first == NO_NODE) return NO_NODE;

    if (c.kind() != .BarToken) return first;
    let members = std.ArrayListUnmanaged(NodeId).empty;
    defer members.deinit(c.alloc);
    try members.append(c.alloc, first);
    while (c.eat(.BarToken)) {
        const m = try parseIntersectionType(c);
        if (m != NO_NODE) try members.append(c.alloc, m);
    }
    const fn_node = c.tree.nodes.items[first];
    const uid = try c.tree.addNode(AstNode{
        kind: .UnionType,
        full_start: fn_node.full_start,
        start: fn_node.start,
        end: c.prevEnd(),
    });
    try c.tree.setChildren(uid, members.items);
    return uid;
}

fn parseIntersectionType(c: *ParserCursor): NodeId! {
    let first = try parsePostfixType(c);
    if (first == NO_NODE) return NO_NODE;

    if (c.kind() != .AmpersandToken) return first;
    let members = std.ArrayListUnmanaged(NodeId).empty;
    defer members.deinit(c.alloc);
    try members.append(c.alloc, first);
    while (c.eat(.AmpersandToken)) {
        const m = try parsePostfixType(c);
        if (m != NO_NODE) try members.append(c.alloc, m);
    }
    const fn_node = c.tree.nodes.items[first];
    const iid = try c.tree.addNode(AstNode{
        kind: .IntersectionType,
        full_start: fn_node.full_start,
        start: fn_node.start,
        end: c.prevEnd(),
    });
    try c.tree.setChildren(iid, members.items);
    return iid;
}

fn parsePostfixType(c: *ParserCursor): NodeId! {
    let ty = try parsePrimaryType(c);
    if (ty == NO_NODE) return NO_NODE;

    while (c.kind() == .OpenBracketToken) {
        if (c.peekAt(1).kind == .CloseBracketToken) {
            * = c.advance();
            * = c.advance();
            const tn = c.tree.nodes.items[ty];
            const aid = try c.tree.addNode(AstNode{
                kind: .ArrayType,
                full_start: tn.full_start,
                start: tn.start,
                end: c.prevEnd(),
                type_node: ty,
            });
            try c.tree.setChild1(aid, ty);
            ty = aid;
        } else {
            * = c.advance();
            const idx_ty = try parseTypeNode(c);
            * = c.eat(.CloseBracketToken);
            const tn = c.tree.nodes.items[ty];
            const iid = try c.tree.addNode(AstNode{
                kind: .IndexedAccessType,
                full_start: tn.full_start,
                start: tn.start,
                end: c.prevEnd(),
                aux_node: ty,
                type_node: idx_ty,
            });
            if (idx_ty != NO_NODE) {
                try c.tree.setChild2(iid, ty, idx_ty);
            } else {
                try c.tree.setChild1(iid, ty);
            }
            ty = iid;
        }
    }
    return ty;
}

fn parsePrimaryType(c: *ParserCursor): NodeId! {
    const tok = c.peek();
    if (isKeywordTypeKind(tok.kind)) {
        * = c.advance();
        return try c.makeTokenNode(tok);
    }
    if (tok.kind == .KeyOfKeyword or tok.kind == .ReadonlyKeyword or tok.kind == .UniqueKeyword or tok.kind == .InferKeyword) {
        * = c.advance();
        const inner = try parsePostfixType(c);
        const id = try c.tree.addNode(AstNode{
            kind: if (tok.kind == .InferKeyword) .InferType else .TypeOperator,
            full_start: tok.full_start,
            start: tok.start,
            end: c.prevEnd(),
            operator_kind: tok.kind,
            type_node: inner,
        });
        if (inner != NO_NODE) try c.tree.setChild1(id, inner);
        return id;
    }
    if (tok.kind == .TypeOfKeyword) {
        * = c.advance();
        const name_id = try parseEntityName(c);
        const id = try c.tree.addNode(AstNode{
            kind: .TypeQuery,
            full_start: tok.full_start,
            start: tok.start,
            end: c.prevEnd(),
            name_node: name_id,
        });
        if (name_id != NO_NODE) try c.tree.setChild1(id, name_id);
        return id;
    }
    if (tok.kind == .StringLiteral or tok.kind == .NumericLiteral or tok.kind == .TrueKeyword or tok.kind == .FalseKeyword) {
        * = c.advance();
        const lit = try c.makeTokenNode(tok);
        const id = try c.tree.addNode(AstNode{
            kind: .LiteralType,
            full_start: tok.full_start,
            start: tok.start,
            end: tok.end,
            extra_node: lit,
        });
        try c.tree.setChild1(id, lit);
        return id;
    }
    // Tuple type `[A, B]`
    if (tok.kind == .OpenBracketToken) {
        * = c.advance();
        let elems = std.ArrayListUnmanaged(NodeId).empty;
        defer elems.deinit(c.alloc);
        while (!c.isEof() and c.kind() != .CloseBracketToken) {
            const el = try parseTypeNode(c);
            if (el != NO_NODE) try elems.append(c.alloc, el);
            if (!c.eat(.CommaToken)) break;
        }
        * = c.eat(.CloseBracketToken);
        const id = try c.tree.addNode(AstNode{
            kind: .TupleType,
            full_start: tok.full_start,
            start: tok.start,
            end: c.prevEnd(),
        });
        try c.tree.setChildren(id, elems.items);
        return id;
    }
    // Type literal `{ a: number; b?: string }`
    if (tok.kind == .OpenBraceToken) {
        * = c.advance();
        let members = std.ArrayListUnmanaged(NodeId).empty;
        defer members.deinit(c.alloc);
        while (!c.isEof() and c.kind() != .CloseBraceToken) {
            const before = c.idx;
            const m = try parseInlineTypeMember(c);
            if (m != NO_NODE) try members.append(c.alloc, m);
            if (c.idx == before and !c.isEof()) * = c.advance();
        }
        * = c.eat(.CloseBraceToken);
        const id = try c.tree.addNode(AstNode{
            kind: .TypeLiteral,
            full_start: tok.full_start,
            start: tok.start,
            end: c.prevEnd(),
        });
        try c.tree.setChildren(id, members.items);
        return id;
    }
    // Parenthesized type `(T)` or Function type `(a: T) => R`
    if (tok.kind == .OpenParenToken) {
        const after = c.skipBalancedTokens(c.idx, .OpenParenToken, .CloseParenToken);
        if (after < c.tokens.len and c.tokens[after].kind == .EqualsGreaterThanToken) {
            let kids = std.ArrayListUnmanaged(NodeId).empty;
            defer kids.deinit(c.alloc);
            try parseTypeParamList(c, &kids);
            * = c.eat(.EqualsGreaterThanToken);
            const ret = try parseTypeNode(c);
            if (ret != NO_NODE) try kids.append(c.alloc, ret);
            const id = try c.tree.addNode(AstNode{
                kind: .FunctionType,
                full_start: tok.full_start,
                start: tok.start,
                end: c.prevEnd(),
                type_node: ret,
            });
            try c.tree.setChildren(id, kids.items);
            return id;
        }
        * = c.advance();
        const inner = try parseTypeNode(c);
        * = c.eat(.CloseParenToken);
        const id = try c.tree.addNode(AstNode{
            kind: .ParenthesizedType,
            full_start: tok.full_start,
            start: tok.start,
            end: c.prevEnd(),
            type_node: inner,
        });
        if (inner != NO_NODE) try c.tree.setChild1(id, inner);
        return id;
    }
    // Type reference `Foo<A, B>` or `Ns.Foo<A>`
    if (isIdentifierOrKeyword(tok.kind)) {
        const name_id = try parseEntityName(c);
        let kids = std.ArrayListUnmanaged(NodeId).empty;
        defer kids.deinit(c.alloc);
        try kids.append(c.alloc, name_id);
        if (c.eat(.LessThanToken)) {
            while (!c.isEof() and c.kind() != .GreaterThanToken) {
                const arg = try parseTypeNode(c);
                if (arg != NO_NODE) try kids.append(c.alloc, arg);
                if (!c.eat(.CommaToken)) break;
            }
            * = c.eat(.GreaterThanToken);
        }
        const id = try c.tree.addNode(AstNode{
            kind: .TypeReference,
            full_start: tok.full_start,
            start: tok.start,
            end: c.prevEnd(),
            name_node: name_id,
        });
        try c.tree.setChildren(id, kids.items);
        return id;
    }
    return NO_NODE;
}

fn parseTypeParamList(c: *ParserCursor, out: *std.ArrayListUnmanaged(NodeId)): !void {
    if (!c.eat(.OpenParenToken)) return;
    while (!c.isEof() and c.kind() != .CloseParenToken) {
        const p_tok = c.peek();
        let p_flags: u32 = NodeFlags.None;
        if (c.eat(.DotDotDotToken)) p_flags |= NodeFlags.DotDotDotToken;
        const name_id = try c.parseIdentifierNode();
        if (c.eat(.QuestionToken)) p_flags |= NodeFlags.QuestionToken;
        let ty_id: NodeId = NO_NODE;
        if (c.eat(.ColonToken)) {
            ty_id = try parseTypeNode(c);
        }
        const pid = try c.tree.addNode(AstNode{
            kind: .Parameter,
            full_start: p_tok.full_start,
            start: p_tok.start,
            end: c.prevEnd(),
            node_flags: p_flags,
            name_node: name_id,
            type_node: ty_id,
        });
        if (ty_id != NO_NODE) {
            try c.tree.setChild2(pid, name_id, ty_id);
        } else {
            try c.tree.setChild1(pid, name_id);
        }
        try out.append(c.alloc, pid);
        if (!c.eat(.CommaToken)) break;
    }
    * = c.eat(.CloseParenToken);
}

fn parseInlineTypeMember(c: *ParserCursor): NodeId! {
    if (c.kind() == .SemicolonToken or c.kind() == .CommaToken) {
        * = c.advance();
        return NO_NODE;
    }
    const first = c.peek();
    let mods: u32 = ModifierFlags.None;
    if (c.kind() == .ReadonlyKeyword and c.peekAt(1).kind != .ColonToken) {
        mods |= ModifierFlags.Readonly;
        * = c.advance();
    }
    const name_id = try c.parseIdentifierNode();
    let flags: u32 = NodeFlags.None;
    if (c.eat(.QuestionToken)) flags |= NodeFlags.QuestionToken;
    let ty_id: NodeId = NO_NODE;
    if (c.eat(.ColonToken)) {
        ty_id = try parseTypeNode(c);
    }
    if (!c.eat(.SemicolonToken)) * = c.eat(.CommaToken);
    const id = try c.tree.addNode(AstNode{
        kind: .PropertySignature,
        full_start: first.full_start,
        start: first.start,
        end: c.prevEnd(),
        modifier_flags: mods,
        node_flags: flags,
        name_node: name_id,
        type_node: ty_id,
    });
    if (ty_id != NO_NODE) {
        try c.tree.setChild2(id, name_id, ty_id);
    } else {
        try c.tree.setChild1(id, name_id);
    }
    return id;
}

/// Parse a dotted entity name `Foo.Bar.Baz`.
pub fn parseEntityName(c: *ParserCursor): NodeId! {
    let left = try c.parseIdentifierNode();
    while (c.eat(.DotToken)) {
        const right = try c.parseIdentifierNode();
        const ln = c.tree.nodes.items[left];
        const qid = try c.tree.addNode(AstNode{
            kind: .QualifiedName,
            full_start: ln.full_start,
            start: ln.start,
            end: c.prevEnd(),
            aux_node: left,
            name_node: right,
        });
        try c.tree.setChild2(qid, left, right);
        left = qid;
    }
    return left;
}

/// Parsed JSDoc tag entry extracted from a `/** ... */` comment.
pub struct ParsedJsDocTag {
    tag_name: string = "",
    comment: string = "",
}

/// Parsed JSDoc block containing description and tags.
pub struct ParsedJsDoc {
    raw_text: string = "",
    description: []u8 = "",
    tags: std.ArrayListUnmanaged(ParsedJsDocTag) = std.ArrayListUnmanaged(ParsedJsDocTag).empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.description.len > 0) alloc.free(_.description);
        _.tags.deinit(alloc);
    }
}

/// Parse a `/** ... */` JSDoc comment range into structured description and `@tag` entries.
pub fn parseJsDocComment(alloc: std.mem.Allocator, source: string, range: CommentRange): ParsedJsDoc! {
    const raw = range.getText(source);
    let inner = raw;
    if (std.mem.startsWith(u8, inner, "/**")) inner = inner[3..];
    if (std.mem.endsWith(u8, inner, "*/")) inner = inner[0 .. inner.len - 2];

    let desc_buf = std.ArrayListUnmanaged(u8).empty;
    errdefer desc_buf.deinit(alloc);
    let tags = std.ArrayListUnmanaged(ParsedJsDocTag).empty;
    errdefer tags.deinit(alloc);

    let in_tags = false;
    let it = std.mem.splitScalar(u8, inner, '\n');
    while (raw_line := it.next()) {
        let line = std.mem.trim(u8, raw_line, " \t\r");
        if (line.len > 0 and line[0] == '*') {
            line = std.mem.trim(u8, line[1..], " \t");
        }
        if (line.len > 1 and line[0] == '@') {
            in_tags = true;
            let sp: usize = 1;
            while (sp < line.len and !isSpace(line[sp])) {
                sp += 1;
            }
            const tag_name = line[1..sp];
            const tag_rest = if (sp < line.len) std.mem.trim(u8, line[sp..], " \t") else "";
            try tags.append(alloc, ParsedJsDocTag{
                tag_name: tag_name,
                comment: tag_rest,
            });
        } else if (!in_tags and line.len > 0) {
            if (desc_buf.items.len > 0) try desc_buf.append(alloc, '\n');
            try desc_buf.appendSlice(alloc, line);
        }
    }

    return ParsedJsDoc{
        raw_text: raw,
        description: try desc_buf.toOwnedSlice(alloc),
        tags: tags,
    };
}

/// Parse `import ... from "..."`.
pub fn parseImportDecl(c: *ParserCursor): NodeId! {
    const imp_tok = c.advance(); // `import`
    let node_flags: u32 = NodeFlags.None;
    let children = std.ArrayListUnmanaged(NodeId).empty;
    defer children.deinit(c.alloc);

    // Side-effect import: `import "mod";`
    if (c.kind() == .StringLiteral) {
        const mod_tok = c.advance();
        const mod_id = try c.makeTokenNode(mod_tok);
        try children.append(c.alloc, mod_id);
        c.eatSemicolon();
        const id = try c.tree.addNode(AstNode{
            kind: .ImportDeclaration,
            full_start: imp_tok.full_start,
            start: imp_tok.start,
            end: c.prevEnd(),
            aux_node: mod_id,
        });
        try c.tree.setChildren(id, children.items);
        return id;
    }

    // `import type ...`
    if (c.kind() == .TypeKeyword and c.peekAt(1).kind != .FromKeyword and c.peekAt(1).kind != .CommaToken) {
        node_flags |= NodeFlags.TypeOnly;
        * = c.advance();
    }

    // Default import identifier
    let default_id: NodeId = NO_NODE;
    if (isIdentifierOrKeyword(c.kind()) and c.kind() != .FromKeyword) {
        default_id = try c.parseIdentifierNode();
        try children.append(c.alloc, default_id);
        * = c.eat(.CommaToken);
    }

    // Namespace import `* as ns`
    if (c.kind() == .AsteriskToken) {
        const star_tok = c.advance();
        * = c.eat(.AsKeyword);
        const ns_name = try c.parseIdentifierNode();
        const ns_id = try c.tree.addNode(AstNode{
            kind: .NamespaceImport,
            full_start: star_tok.full_start,
            start: star_tok.start,
            end: c.prevEnd(),
            name_node: ns_name,
        });
        try c.tree.setChild1(ns_id, ns_name);
        try children.append(c.alloc, ns_id);
    }

    // Named imports `{ a, b as c, type d }`
    if (c.kind() == .OpenBraceToken) {
        const open_tok = c.advance();
        let specs = std.ArrayListUnmanaged(NodeId).empty;
        defer specs.deinit(c.alloc);
        while (!c.isEof() and c.kind() != .CloseBraceToken) {
            const s_start = c.peek();
            let s_flags: u32 = NodeFlags.None;
            if (c.kind() == .TypeKeyword and isIdentifierOrKeyword(c.peekAt(1).kind) and c.peekAt(1).kind != .AsKeyword) {
                s_flags |= NodeFlags.TypeOnly;
                * = c.advance();
            }
            const first_name = try c.parseIdentifierNode();
            let alias_id: NodeId = NO_NODE;
            if (c.eat(.AsKeyword)) {
                alias_id = try c.parseIdentifierNode();
            }
            const spec_id = try c.tree.addNode(AstNode{
                kind: .ImportSpecifier,
                full_start: s_start.full_start,
                start: s_start.start,
                end: c.prevEnd(),
                node_flags: s_flags,
                name_node: first_name,
                aux_node: alias_id,
            });
            if (alias_id != NO_NODE) {
                try c.tree.setChild2(spec_id, first_name, alias_id );
            } else {
                try c.tree.setChild1(spec_id, first_name);
            }
            try specs.append(c.alloc, spec_id);
            if (!c.eat(.CommaToken)) break;
        }
        * = c.eat(.CloseBraceToken);
        const named_id = try c.tree.addNode(AstNode{
            kind: .NamedImports,
            full_start: open_tok.full_start,
            start: open_tok.start,
            end: c.prevEnd(),
        });
        try c.tree.setChildren(named_id, specs.items);
        try children.append(c.alloc, named_id);
    }

    // `from "module"`
    let mod_spec_id: NodeId = NO_NODE;
    if (c.eat(.FromKeyword)) {
        if (c.kind() == .StringLiteral) {
            const m_tok = c.advance();
            mod_spec_id = try c.makeTokenNode(m_tok);
            try children.append(c.alloc, mod_spec_id);
        }
    }
    // Optional import attributes `with { type: "json" }` / `assert { ... }`
    if ((c.kind() == .WithKeyword or c.kind() == .AssertKeyword) and c.peekAt(1).kind == .OpenBraceToken) {
        * = c.advance();
        c.idx = c.skipBalancedTokens(c.idx, .OpenBraceToken, .CloseBraceToken);
    }
    c.eatSemicolon();

    const decl_id = try c.tree.addNode(AstNode{
        kind: .ImportDeclaration,
        full_start: imp_tok.full_start,
        start: imp_tok.start,
        end: c.prevEnd(),
        node_flags: node_flags,
        name_node: default_id,
        aux_node: mod_spec_id,
    });
    try c.tree.setChildren(decl_id, children.items);
    return decl_id;
}

/// Parse `export { ... } from "..."` or `export * [as ns] from "..."`.
pub fn parseExportDecl(c: *ParserCursor, is_type_only: bool): NodeId! {
    const exp_tok = c.advance(); // `export`
    let node_flags: u32 = if (is_type_only) NodeFlags.TypeOnly else NodeFlags.None;
    if (is_type_only) {
        * = c.advance(); // `type`
    }
    let children = std.ArrayListUnmanaged(NodeId).empty;
    defer children.deinit(c.alloc);

    if (c.kind() == .AsteriskToken) {
        const star_tok = c.advance();
        let ns_name: NodeId = NO_NODE;
        if (c.eat(.AsKeyword)) {
            ns_name = try c.parseIdentifierNode();
            const ns_id = try c.tree.addNode(AstNode{
                kind: .NamespaceExport,
                full_start: star_tok.full_start,
                start: star_tok.start,
                end: c.prevEnd(),
                name_node: ns_name,
            });
            try c.tree.setChild1(ns_id, ns_name);
            try children.append(c.alloc, ns_id);
        }
    } else if (c.kind() == .OpenBraceToken) {
        const open_tok = c.advance();
        let specs = std.ArrayListUnmanaged(NodeId).empty;
        defer specs.deinit(c.alloc);
        while (!c.isEof() and c.kind() != .CloseBraceToken) {
            const s_start = c.peek();
            let s_flags: u32 = NodeFlags.None;
            if (c.kind() == .TypeKeyword and isIdentifierOrKeyword(c.peekAt(1).kind) and c.peekAt(1).kind != .AsKeyword) {
                s_flags |= NodeFlags.TypeOnly;
                * = c.advance();
            }
            const first_name = try c.parseIdentifierNode();
            let alias_id: NodeId = NO_NODE;
            if (c.eat(.AsKeyword)) {
                alias_id = try c.parseIdentifierNode();
            }
            const spec_id = try c.tree.addNode(AstNode{
                kind: .ExportSpecifier,
                full_start: s_start.full_start,
                start: s_start.start,
                end: c.prevEnd(),
                node_flags: s_flags,
                name_node: first_name,
                aux_node: alias_id,
            });
            if (alias_id != NO_NODE) {
                try c.tree.setChild2(spec_id, first_name, alias_id );
            } else {
                try c.tree.setChild1(spec_id, first_name);
            }
            try specs.append(c.alloc, spec_id);
            if (!c.eat(.CommaToken)) break;
        }
        * = c.eat(.CloseBraceToken);
        const named_id = try c.tree.addNode(AstNode{
            kind: .NamedExports,
            full_start: open_tok.full_start,
            start: open_tok.start,
            end: c.prevEnd(),
        });
        try c.tree.setChildren(named_id, specs.items);
        try children.append(c.alloc, named_id);
    }

    let mod_spec_id: NodeId = NO_NODE;
    if (c.eat(.FromKeyword)) {
        if (c.kind() == .StringLiteral) {
            const m_tok = c.advance();
            mod_spec_id = try c.makeTokenNode(m_tok);
            try children.append(c.alloc, mod_spec_id);
        }
    }
    c.eatSemicolon();

    const decl_id = try c.tree.addNode(AstNode{
        kind: .ExportDeclaration,
        full_start: exp_tok.full_start,
        start: exp_tok.start,
        end: c.prevEnd(),
        modifier_flags: ModifierFlags.Export,
        node_flags: node_flags,
        aux_node: mod_spec_id,
    });
    try c.tree.setChildren(decl_id, children.items);
    return decl_id;
}

