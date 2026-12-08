// Recursive-descent + Pratt-precedence TypeScript AST parser building an AstTree.
import { strEq } from "cap:ascii";
import {
    SyntaxKind, ModifierFlags, NodeFlags, isModifierKind, modifierFlagFromKind,
    isIdentifierOrKeyword, isBinaryOperator, getBinaryOperatorPrecedence,
    isRightAssociativeOperator, isPrefixUnaryOperator, isPostfixUnaryOperator,
} from "./syntax_kind.cp";
import { Scanner, Token, CommentRange } from "./scanner.cp";
import { AstTree, AstNode, NodeId, NO_NODE, ParseDiagnostic } from "./ast_node.cp";
import { ParserCursor, parseTypeNode, parseTypeParameters as parseTypeParamsHelper, parseImportDecl, parseExportDecl } from "./parser_types.cp";
const std = @import("std");

/// Parse TypeScript source text into a complete `AstTree`.
pub fn parseSourceFile(alloc: std.mem.Allocator, text: string): AstTree! {
    let tree = try AstTree.init(alloc, text);
    errdefer tree.deinit();

    let scanner = Scanner.init(tree.source_text);
    let scan_res = try scanner.scanAll(alloc);
    defer scan_res.tokens.deinit(alloc);

    // Move comments into AstTree
    tree.comments = scan_res.comments;
    scan_res.comments = std.ArrayListUnmanaged(CommentRange).empty;

    let parser = Parser{
        alloc: alloc,
        tree: &tree,
        tokens: scan_res.tokens.items,
        idx: 0,
    };
    try parser.parseRoot();
    return tree;
}

/// Internal recursive-descent TypeScript parser state.
pub struct Parser {
    alloc: std.mem.Allocator,
    tree: *AstTree,
    tokens: []const Token,
    idx: usize = 0,
    depth: usize = 0,

    fn peek(): Token {
        if (_.idx >= _.tokens.len) {
            return Token{ kind: .EndOfFileToken, full_start: _.tree.source_text.len, start: _.tree.source_text.len, end: _.tree.source_text.len };
        }
        return _.tokens[_.idx];
    }

    fn peekAt(offset: usize): Token {
        const pos = _.idx + offset;
        if (pos >= _.tokens.len) {
            return Token{ kind: .EndOfFileToken, full_start: _.tree.source_text.len, start: _.tree.source_text.len, end: _.tree.source_text.len };
        }
        return _.tokens[pos];
    }

    fn kind(): SyntaxKind {
        return _.peek().kind;
    }

    fn isEof(): bool {
        return _.kind() == .EndOfFileToken;
    }

    fn advance(*_): Token {
        const tok = _.peek();
        if (_.idx + 1 < _.tokens.len) {
            _.idx += 1;
        }
        return tok;
    }

    fn prevEnd(): usize {
        if (_.idx == 0) return 0;
        return _.tokens[_.idx - 1].end;
    }

    fn eat(*_, k: SyntaxKind): bool {
        if (_.kind() == k) {
            * = _.advance();
            return true;
        }
        return false;
    }

    fn expect(*_, k: SyntaxKind, msg: string): !void {
        if (_.kind() == k) {
            * = _.advance();
            return;
        }
        try _.addDiagnostic(msg);
    }

    fn eatSemicolon(*_) {
        if (_.kind() == .SemicolonToken) {
            * = _.advance();
        }
    }

    fn addDiagnostic(*_, msg: string): !void {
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

    fn makeTokenNode(*_, tok: Token): NodeId! {
        return try _.tree.addNode(AstNode{
            kind: tok.kind,
            full_start: tok.full_start,
            start: tok.start,
            end: tok.end,
        });
    }

    fn parseIdentifierNode(*_): NodeId! {
        const tok = _.advance();
        return try _.tree.addNode(AstNode{
            kind: if (tok.kind == .PrivateIdentifier) .PrivateIdentifier else .Identifier,
            full_start: tok.full_start,
            start: tok.start,
            end: tok.end,
        });
    }

    /// Parse the root SourceFile node.
    pub fn parseRoot(*_): !void {
        const root_id = try _.tree.addNode(AstNode{
            kind: .SourceFile,
            full_start: 0,
            start: 0,
            end: _.tree.source_text.len,
        });
        _.tree.root_id = root_id;

        let stmts = std.ArrayListUnmanaged(NodeId).empty;
        defer stmts.deinit(_.alloc);

        while (!_.isEof()) {
            const before = _.idx;
            const stmt_id = try _.parseStatement();
            if (stmt_id != NO_NODE) {
                try stmts.append(_.alloc, stmt_id);
            }
            if (_.idx == before and !_.isEof()) {
                * = _.advance();
            }
        }
        try _.tree.setChildren(root_id, stmts.items);
    }

    /// Parse any top-level or block statement / declaration.
    pub fn parseStatement(*_): NodeId! {
        if (_.depth > 128) {
            * = _.advance();
            return NO_NODE;
        }
        _.depth += 1;
        defer _.depth -= 1;

        const first_tok = _.peek();

        // Empty statement `;`
        if (first_tok.kind == .SemicolonToken) {
            const tok = _.advance();
            return try _.tree.addNode(AstNode{
                kind: .EmptyStatement,
                full_start: tok.full_start,
                start: tok.start,
                end: tok.end,
            });
        }

        // Import / Export statements
        if (first_tok.kind == .ImportKeyword) {
            const next = _.peekAt(1).kind;
            if (next != .OpenParenToken and next != .DotToken) {
                return try _.parseImportDeclaration();
            }
        }
        if (first_tok.kind == .ExportKeyword) {
            const next = _.peekAt(1).kind;
            if (next == .EqualsToken) {
                return try _.parseExportAssignment(true);
            }
            if (next == .OpenBraceToken or next == .AsteriskToken) {
                return try _.parseExportDeclaration(false);
            }
            if (next == .TypeKeyword and (_.peekAt(2).kind == .OpenBraceToken or _.peekAt(2).kind == .AsteriskToken)) {
                return try _.parseExportDeclaration(true);
            }
            if (next == .DefaultKeyword) {
                const after_def = _.peekAt(2).kind;
                if (after_def != .ClassKeyword and after_def != .FunctionKeyword and
                    after_def != .AsyncKeyword and after_def != .AbstractKeyword and
                    after_def != .InterfaceKeyword)
                {
                    return try _.parseExportAssignment(false);
                }
            }
        }

        // Collect leading decorators & modifiers if this looks like a declaration
        if (_.startsDeclaration()) {
            return try _.parseDecoratedOrModifiedDeclaration();
        }

        // Control-flow statements
        return switch (first_tok.kind) {
            .OpenBraceToken => try _.parseBlock(),
            .IfKeyword => try _.parseIfStatement(),
            .WhileKeyword => try _.parseWhileStatement(),
            .DoKeyword => try _.parseDoStatement(),
            .ForKeyword => try _.parseForStatement(),
            .SwitchKeyword => try _.parseSwitchStatement(),
            .TryKeyword => try _.parseTryStatement(),
            .ReturnKeyword => try _.parseReturnStatement(),
            .ThrowKeyword => try _.parseThrowStatement(),
            .BreakKeyword => try _.parseBreakOrContinue(.BreakStatement),
            .ContinueKeyword => try _.parseBreakOrContinue(.ContinueStatement),
            .DebuggerKeyword => try _.parseSimpleKeywordStatement(.DebuggerStatement),
            .VarKeyword, .LetKeyword, .ConstKeyword => try _.parseVariableStatement(first_tok.full_start, first_tok.start, ModifierFlags.None, []),
            else => try _.parseExpressionStatement(),
        };
    }

    fn startsDeclaration(): bool {
        let i = _.idx;
        // Skip leading decorators `@...`
        while (i < _.tokens.len and _.tokens[i].kind == .AtToken) {
            i += 1;
            while (i < _.tokens.len and (isIdentifierOrKeyword(_.tokens[i].kind) or _.tokens[i].kind == .DotToken)) {
                i += 1;
            }
            if (i < _.tokens.len and _.tokens[i].kind == .OpenParenToken) {
                i = _.skipBalancedTokens(i, .OpenParenToken, .CloseParenToken);
            }
        }
        // Skip leading modifiers
        let saw_mod = false;
        while (i < _.tokens.len and isModifierKind(_.tokens[i].kind)) {
            const k = _.tokens[i].kind;
            // `const` alone is a variable statement unless followed by `enum`
            if (k == .ConstKeyword) {
                if (i + 1 < _.tokens.len and _.tokens[i + 1].kind == .EnumKeyword) {
                    return true;
                }
                return saw_mod;
            }
            saw_mod = true;
            i += 1;
        }
        if (i >= _.tokens.len) return false;
        const k = _.tokens[i].kind;
        if (k == .FunctionKeyword or k == .ClassKeyword or k == .InterfaceKeyword or
            k == .EnumKeyword or k == .NamespaceKeyword or k == .ModuleKeyword)
        {
            return true;
        }
        if (k == .TypeKeyword) {
            // `type Foo = ...` vs expression `type = 1`
            if (i + 1 < _.tokens.len and isIdentifierOrKeyword(_.tokens[i + 1].kind)) {
                const after = if (i + 2 < _.tokens.len) _.tokens[i + 2].kind else SyntaxKind.EndOfFileToken;
                if (after == .EqualsToken or after == .LessThanToken) return true;
            }
        }
        if (saw_mod and (k == .VarKeyword or k == .LetKeyword or k == .ConstKeyword)) {
            return true;
        }
        return false;
    }

    fn skipBalancedTokens(start_idx: usize, open_k: SyntaxKind, close_k: SyntaxKind): usize {
        let i = start_idx;
        let depth: usize = 0;
        while (i < _.tokens.len) {
            if (_.tokens[i].kind == open_k) {
                depth += 1;
            } else if (_.tokens[i].kind == close_k) {
                if (depth > 0) depth -= 1;
                i += 1;
                if (depth == 0) return i;
                continue;
            }
            i += 1;
        }
        return i;
    }

    fn parseDecorators(*_, out: *std.ArrayListUnmanaged(NodeId)): !void {
        while (_.kind() == .AtToken) {
            const at_tok = _.advance();
            const expr_id = try _.parseLeftHandSideExpression();
            const dec_id = try _.tree.addNode(AstNode{
                kind: .Decorator,
                full_start: at_tok.full_start,
                start: at_tok.start,
                end: _.prevEnd(),
                extra_node: expr_id,
            });
            if (expr_id != NO_NODE) {
                try _.tree.setChild1(dec_id, expr_id);
            }
            try out.append(_.alloc, dec_id);
        }
    }

    fn parseDecoratedOrModifiedDeclaration(*_): NodeId! {
        const first_tok = _.peek();
        let decorators = std.ArrayListUnmanaged(NodeId).empty;
        defer decorators.deinit(_.alloc);
        try _.parseDecorators(&decorators);

        let mod_flags: u32 = ModifierFlags.None;
        while (isModifierKind(_.kind())) {
            // Stop before `const` if it's a variable declaration (not `const enum`)
            if (_.kind() == .ConstKeyword and _.peekAt(1).kind != .EnumKeyword) {
                break;
            }
            mod_flags |= modifierFlagFromKind(_.kind());
            * = _.advance();
        }

        const k = _.kind();
        if (k == .FunctionKeyword) {
            return try _.parseFunctionDeclaration(first_tok.full_start, first_tok.start, mod_flags, decorators.items);
        }
        if (k == .ClassKeyword) {
            return try _.parseClassDeclaration(first_tok.full_start, first_tok.start, mod_flags, decorators.items);
        }
        if (k == .InterfaceKeyword) {
            return try _.parseInterfaceDeclaration(first_tok.full_start, first_tok.start, mod_flags);
        }
        if (k == .TypeKeyword) {
            return try _.parseTypeAliasDeclaration(first_tok.full_start, first_tok.start, mod_flags);
        }
        if (k == .EnumKeyword) {
            return try _.parseEnumDeclaration(first_tok.full_start, first_tok.start, mod_flags);
        }
        if (k == .NamespaceKeyword or k == .ModuleKeyword) {
            return try _.parseModuleDeclaration(first_tok.full_start, first_tok.start, mod_flags);
        }
        if (k == .VarKeyword or k == .LetKeyword or k == .ConstKeyword) {
            return try _.parseVariableStatement(first_tok.full_start, first_tok.start, mod_flags, decorators.items);
        }
        return try _.parseExpressionStatement();
    }

    fn parseImportDeclaration(*_): NodeId! {
        let cur = ParserCursor{ alloc: _.alloc, tree: _.tree, tokens: _.tokens, idx: _.idx, depth: _.depth };
        const res = try parseImportDecl(&cur);
        _.idx = cur.idx;
        return res;
    }

    fn parseExportDeclaration(*_, is_type_only: bool): NodeId! {
        let cur = ParserCursor{ alloc: _.alloc, tree: _.tree, tokens: _.tokens, idx: _.idx, depth: _.depth };
        const res = try parseExportDecl(&cur, is_type_only);
        _.idx = cur.idx;
        return res;
    }

    /// Parse `export default expr;` or `export = expr;`.
    fn parseExportAssignment(*_, is_equals: bool): NodeId! {
        const exp_tok = _.advance(); // `export`
        * = _.advance(); // `default` or `=`
        const expr_id = try _.parseExpression();
        _.eatSemicolon();
        const decl_id = try _.tree.addNode(AstNode{
            kind: .ExportAssignment,
            full_start: exp_tok.full_start,
            start: exp_tok.start,
            end: _.prevEnd(),
            modifier_flags: if (is_equals) ModifierFlags.Export else ModifierFlags.ExportDefault,
            node_flags: if (is_equals) NodeFlags.ExportEquals else NodeFlags.None,
            extra_node: expr_id,
        });
        if (expr_id != NO_NODE) {
            try _.tree.setChild1(decl_id, expr_id);
        }
        return decl_id;
    }

    /// Parse `<T extends U = V, ...>` type parameter list (delegates to parser_types).
    fn parseTypeParameters(*_, out: *std.ArrayListUnmanaged(NodeId)): !void {
        let cur = ParserCursor{
            alloc: _.alloc,
            tree: _.tree,
            tokens: _.tokens,
            idx: _.idx,
            depth: _.depth,
        };
        try parseTypeParamsHelper(&cur, out);
        _.idx = cur.idx;
    }

    /// Parse `(a: T, b?: U = 1, ...rest: V[])` parameter list.
    fn parseParameters(*_, out: *std.ArrayListUnmanaged(NodeId)): !void {
        if (!_.eat(.OpenParenToken)) return;
        while (!_.isEof() and _.kind() != .CloseParenToken) {
            const p_tok = _.peek();
            let p_kids = std.ArrayListUnmanaged(NodeId).empty;
            defer p_kids.deinit(_.alloc);

            try _.parseDecorators(&p_kids);

            let p_mods: u32 = ModifierFlags.None;
            while (isModifierKind(_.kind())) {
                p_mods |= modifierFlagFromKind(_.kind());
                * = _.advance();
            }

            let p_flags: u32 = NodeFlags.None;
            if (_.eat(.DotDotDotToken)) {
                p_flags |= NodeFlags.DotDotDotToken;
            }

            const name_id = try _.parseBindingName();
            if (name_id != NO_NODE) try p_kids.append(_.alloc, name_id);

            if (_.eat(.QuestionToken)) {
                p_flags |= NodeFlags.QuestionToken;
            }

            let type_id: NodeId = NO_NODE;
            if (_.eat(.ColonToken)) {
                type_id = try _.parseType();
                if (type_id != NO_NODE) try p_kids.append(_.alloc, type_id);
            }

            let init_id: NodeId = NO_NODE;
            if (_.eat(.EqualsToken)) {
                init_id = try _.parseAssignmentExpression();
                if (init_id != NO_NODE) try p_kids.append(_.alloc, init_id);
            }

            const p_id = try _.tree.addNode(AstNode{
                kind: .Parameter,
                full_start: p_tok.full_start,
                start: p_tok.start,
                end: _.prevEnd(),
                modifier_flags: p_mods,
                node_flags: p_flags,
                name_node: name_id,
                type_node: type_id,
                extra_node: init_id,
            });
            try _.tree.setChildren(p_id, p_kids.items);
            try out.append(_.alloc, p_id);

            if (!_.eat(.CommaToken)) break;
        }
        * = _.eat(.CloseParenToken);
    }

    fn parseBindingName(*_): NodeId! {
        if (_.kind() == .OpenBraceToken) {
            const start_tok = _.peek();
            _.idx = _.skipBalancedTokens(_.idx, .OpenBraceToken, .CloseBraceToken);
            return try _.tree.addNode(AstNode{
                kind: .ObjectBindingPattern,
                full_start: start_tok.full_start,
                start: start_tok.start,
                end: _.prevEnd(),
            });
        }
        if (_.kind() == .OpenBracketToken) {
            const start_tok = _.peek();
            _.idx = _.skipBalancedTokens(_.idx, .OpenBracketToken, .CloseBracketToken);
            return try _.tree.addNode(AstNode{
                kind: .ArrayBindingPattern,
                full_start: start_tok.full_start,
                start: start_tok.start,
                end: _.prevEnd(),
            });
        }
        return try _.parseIdentifierNode();
    }

    /// Parse `function[*] name<T>(params): ReturnType { ... }`.
    fn parseFunctionDeclaration(*_, full_start: usize, start: usize, mod_flags: u32, decorators: []const NodeId): NodeId! {
        * = _.advance(); // `function`
        let node_flags: u32 = NodeFlags.None;
        if (_.eat(.AsteriskToken)) {
            node_flags |= NodeFlags.Generator;
        }

        let kids = std.ArrayListUnmanaged(NodeId).empty;
        defer kids.deinit(_.alloc);
        for (d of decorators) try kids.append(_.alloc, d);

        let name_id: NodeId = NO_NODE;
        if (isIdentifierOrKeyword(_.kind())) {
            name_id = try _.parseIdentifierNode();
            try kids.append(_.alloc, name_id);
        }

        try _.parseTypeParameters(&kids);
        try _.parseParameters(&kids);

        let ret_type_id: NodeId = NO_NODE;
        if (_.eat(.ColonToken)) {
            ret_type_id = try _.parseType();
            if (ret_type_id != NO_NODE) try kids.append(_.alloc, ret_type_id);
        }

        let body_id: NodeId = NO_NODE;
        if (_.kind() == .OpenBraceToken) {
            body_id = try _.parseBlock();
            try kids.append(_.alloc, body_id);
        } else {
            _.eatSemicolon();
        }

        const fn_id = try _.tree.addNode(AstNode{
            kind: .FunctionDeclaration,
            full_start: full_start,
            start: start,
            end: _.prevEnd(),
            modifier_flags: mod_flags,
            node_flags: node_flags,
            name_node: name_id,
            type_node: ret_type_id,
            extra_node: body_id,
        });
        try _.tree.setChildren(fn_id, kids.items);
        return fn_id;
    }

    /// Parse `class Name<T> extends Base implements I1, I2 { ... }`.
    fn parseClassDeclaration(*_, full_start: usize, start: usize, mod_flags: u32, decorators: []const NodeId): NodeId! {
        * = _.advance(); // `class`
        let kids = std.ArrayListUnmanaged(NodeId).empty;
        defer kids.deinit(_.alloc);
        for (d of decorators) try kids.append(_.alloc, d);

        let name_id: NodeId = NO_NODE;
        if (isIdentifierOrKeyword(_.kind()) and _.kind() != .ExtendsKeyword and _.kind() != .ImplementsKeyword) {
            name_id = try _.parseIdentifierNode();
            try kids.append(_.alloc, name_id);
        }

        try _.parseTypeParameters(&kids);

        // Heritage clauses: `extends ...` and `implements ...`
        while (_.kind() == .ExtendsKeyword or _.kind() == .ImplementsKeyword) {
            const h_tok = _.advance();
            let h_types = std.ArrayListUnmanaged(NodeId).empty;
            defer h_types.deinit(_.alloc);
            while (!_.isEof() and _.kind() != .OpenBraceToken and _.kind() != .ImplementsKeyword and _.kind() != .ExtendsKeyword) {
                const t_id = try _.parseType();
                if (t_id != NO_NODE) try h_types.append(_.alloc, t_id);
                if (!_.eat(.CommaToken)) break;
            }
            const hc_id = try _.tree.addNode(AstNode{
                kind: .HeritageClause,
                full_start: h_tok.full_start,
                start: h_tok.start,
                end: _.prevEnd(),
                operator_kind: h_tok.kind,
            });
            try _.tree.setChildren(hc_id, h_types.items);
            try kids.append(_.alloc, hc_id);
        }

        if (_.eat(.OpenBraceToken)) {
            while (!_.isEof() and _.kind() != .CloseBraceToken) {
                const before = _.idx;
                const member_id = try _.parseClassMember();
                if (member_id != NO_NODE) try kids.append(_.alloc, member_id);
                if (_.idx == before and !_.isEof()) * = _.advance();
            }
            * = _.eat(.CloseBraceToken);
        }

        const cls_id = try _.tree.addNode(AstNode{
            kind: .ClassDeclaration,
            full_start: full_start,
            start: start,
            end: _.prevEnd(),
            modifier_flags: mod_flags,
            name_node: name_id,
        });
        try _.tree.setChildren(cls_id, kids.items);
        return cls_id;
    }

    fn parseClassMember(*_): NodeId! {
        if (_.kind() == .SemicolonToken) {
            const tok = _.advance();
            return try _.tree.addNode(AstNode{
                kind: .SemicolonClassElement,
                full_start: tok.full_start,
                start: tok.start,
                end: tok.end,
            });
        }

        const first_tok = _.peek();
        let kids = std.ArrayListUnmanaged(NodeId).empty;
        defer kids.deinit(_.alloc);

        try _.parseDecorators(&kids);

        let mod_flags: u32 = ModifierFlags.None;
        while (isModifierKind(_.kind())) {
            // Static block `static { ... }`
            if (_.kind() == .StaticKeyword and _.peekAt(1).kind == .OpenBraceToken) {
                * = _.advance();
                const blk = try _.parseBlock();
                try kids.append(_.alloc, blk);
                const sb_id = try _.tree.addNode(AstNode{
                    kind: .ClassStaticBlockDeclaration,
                    full_start: first_tok.full_start,
                    start: first_tok.start,
                    end: _.prevEnd(),
                    modifier_flags: ModifierFlags.Static,
                    extra_node: blk,
                });
                try _.tree.setChildren(sb_id, kids.items);
                return sb_id;
            }
            // Don't consume a modifier keyword if it's actually the member name (e.g., `readonly: boolean` or `static()`)
            const nxt = _.peekAt(1).kind;
            if (nxt == .ColonToken or nxt == .OpenParenToken or nxt == .EqualsToken or nxt == .SemicolonToken or nxt == .QuestionToken) {
                break;
            }
            mod_flags |= modifierFlagFromKind(_.kind());
            * = _.advance();
        }

        // Index signature `[key: string]: any;`
        if (_.kind() == .OpenBracketToken and _.peekAt(2).kind == .ColonToken) {
            return try _.parseIndexSignature(first_tok.full_start, first_tok.start, mod_flags);
        }

        // Constructor
        if (_.kind() == .ConstructorKeyword and _.peekAt(1).kind == .OpenParenToken) {
            * = _.advance();
            try _.parseParameters(&kids);
            let body_id: NodeId = NO_NODE;
            if (_.kind() == .OpenBraceToken) {
                body_id = try _.parseBlock();
                try kids.append(_.alloc, body_id);
            } else {
                _.eatSemicolon();
            }
            const ctor_id = try _.tree.addNode(AstNode{
                kind: .Constructor,
                full_start: first_tok.full_start,
                start: first_tok.start,
                end: _.prevEnd(),
                modifier_flags: mod_flags,
                extra_node: body_id,
            });
            try _.tree.setChildren(ctor_id, kids.items);
            return ctor_id;
        }

        // Get / Set accessor
        let is_getter = false;
        let is_setter = false;
        if (_.kind() == .GetKeyword and isIdentifierOrKeyword(_.peekAt(1).kind) and _.peekAt(1).kind != .OpenParenToken) {
            is_getter = true;
            * = _.advance();
        } else if (_.kind() == .SetKeyword and isIdentifierOrKeyword(_.peekAt(1).kind) and _.peekAt(1).kind != .OpenParenToken) {
            is_setter = true;
            * = _.advance();
        }

        let node_flags: u32 = NodeFlags.None;
        if (_.eat(.AsteriskToken)) {
            node_flags |= NodeFlags.Generator;
        }

        const name_id = try _.parsePropertyName();
        if (name_id != NO_NODE) try kids.append(_.alloc, name_id);

        if (_.eat(.QuestionToken)) {
            node_flags |= NodeFlags.QuestionToken;
        } else if (_.eat(.ExclamationToken)) {
            node_flags |= NodeFlags.ExclamationToken;
        }

        // Method / Accessor vs Property
        if (is_getter or is_setter or _.kind() == .OpenParenToken or _.kind() == .LessThanToken) {
            try _.parseTypeParameters(&kids);
            try _.parseParameters(&kids);
            let ret_type: NodeId = NO_NODE;
            if (_.eat(.ColonToken)) {
                ret_type = try _.parseType();
                if (ret_type != NO_NODE) try kids.append(_.alloc, ret_type);
            }
            let body_id: NodeId = NO_NODE;
            if (_.kind() == .OpenBraceToken) {
                body_id = try _.parseBlock();
                try kids.append(_.alloc, body_id);
            } else {
                _.eatSemicolon();
            }
            const member_kind: SyntaxKind = if (is_getter) .GetAccessor else if (is_setter) .SetAccessor else .MethodDeclaration;
            const m_id = try _.tree.addNode(AstNode{
                kind: member_kind,
                full_start: first_tok.full_start,
                start: first_tok.start,
                end: _.prevEnd(),
                modifier_flags: mod_flags,
                node_flags: node_flags,
                name_node: name_id,
                type_node: ret_type,
                extra_node: body_id,
            });
            try _.tree.setChildren(m_id, kids.items);
            return m_id;
        }

        // Property declaration
        let type_id: NodeId = NO_NODE;
        if (_.eat(.ColonToken)) {
            type_id = try _.parseType();
            if (type_id != NO_NODE) try kids.append(_.alloc, type_id);
        }
        let init_id: NodeId = NO_NODE;
        if (_.eat(.EqualsToken)) {
            init_id = try _.parseAssignmentExpression();
            if (init_id != NO_NODE) try kids.append(_.alloc, init_id);
        }
        _.eatSemicolon();

        const prop_id = try _.tree.addNode(AstNode{
            kind: .PropertyDeclaration,
            full_start: first_tok.full_start,
            start: first_tok.start,
            end: _.prevEnd(),
            modifier_flags: mod_flags,
            node_flags: node_flags,
            name_node: name_id,
            type_node: type_id,
            extra_node: init_id,
        });
        try _.tree.setChildren(prop_id, kids.items);
        return prop_id;
    }

    fn parsePropertyName(*_): NodeId! {
        if (_.kind() == .OpenBracketToken) {
            const open_tok = _.advance();
            const expr_id = try _.parseExpression();
            * = _.eat(.CloseBracketToken);
            const cid = try _.tree.addNode(AstNode{
                kind: .ComputedPropertyName,
                full_start: open_tok.full_start,
                start: open_tok.start,
                end: _.prevEnd(),
                extra_node: expr_id,
            });
            if (expr_id != NO_NODE) try _.tree.setChild1(cid, expr_id);
            return cid;
        }
        if (_.kind() == .StringLiteral or _.kind() == .NumericLiteral) {
            const tok = _.advance();
            return try _.makeTokenNode(tok);
        }
        return try _.parseIdentifierNode();
    }

    fn parseIndexSignature(*_, full_start: usize, start: usize, mod_flags: u32): NodeId! {
        * = _.eat(.OpenBracketToken);
        const param_tok = _.peek();
        const name_id = try _.parseIdentifierNode();
        let key_type: NodeId = NO_NODE;
        if (_.eat(.ColonToken)) {
            key_type = try _.parseType();
        }
        * = _.eat(.CloseBracketToken);
        const param_id = try _.tree.addNode(AstNode{
            kind: .Parameter,
            full_start: param_tok.full_start,
            start: param_tok.start,
            end: _.prevEnd(),
            name_node: name_id,
            type_node: key_type,
        });
        let val_type: NodeId = NO_NODE;
        if (_.eat(.ColonToken)) {
            val_type = try _.parseType();
        }
        if (!_.eat(.SemicolonToken)) {
            * = _.eat(.CommaToken);
        }
        const idx_id = try _.tree.addNode(AstNode{
            kind: .IndexSignature,
            full_start: full_start,
            start: start,
            end: _.prevEnd(),
            modifier_flags: mod_flags,
            name_node: param_id,
            type_node: val_type,
        });
        if (val_type != NO_NODE) {
            try _.tree.setChild2(idx_id, param_id, val_type );
        } else {
            try _.tree.setChild1(idx_id, param_id);
        }
        return idx_id;
    }

    /// Parse `interface Name<T> extends Base1, Base2 { ... }`.
    fn parseInterfaceDeclaration(*_, full_start: usize, start: usize, mod_flags: u32): NodeId! {
        * = _.advance(); // `interface`
        let kids = std.ArrayListUnmanaged(NodeId).empty;
        defer kids.deinit(_.alloc);

        const name_id = try _.parseIdentifierNode();
        try kids.append(_.alloc, name_id);

        try _.parseTypeParameters(&kids);

        if (_.kind() == .ExtendsKeyword) {
            const h_tok = _.advance();
            let h_types = std.ArrayListUnmanaged(NodeId).empty;
            defer h_types.deinit(_.alloc);
            while (!_.isEof() and _.kind() != .OpenBraceToken) {
                const t_id = try _.parseType();
                if (t_id != NO_NODE) try h_types.append(_.alloc, t_id);
                if (!_.eat(.CommaToken)) break;
            }
            const hc_id = try _.tree.addNode(AstNode{
                kind: .HeritageClause,
                full_start: h_tok.full_start,
                start: h_tok.start,
                end: _.prevEnd(),
                operator_kind: .ExtendsKeyword,
            });
            try _.tree.setChildren(hc_id, h_types.items);
            try kids.append(_.alloc, hc_id);
        }

        if (_.eat(.OpenBraceToken)) {
            while (!_.isEof() and _.kind() != .CloseBraceToken) {
                const before = _.idx;
                const m_id = try _.parseTypeMember();
                if (m_id != NO_NODE) try kids.append(_.alloc, m_id);
                if (_.idx == before and !_.isEof()) * = _.advance();
            }
            * = _.eat(.CloseBraceToken);
        }

        const iface_id = try _.tree.addNode(AstNode{
            kind: .InterfaceDeclaration,
            full_start: full_start,
            start: start,
            end: _.prevEnd(),
            modifier_flags: mod_flags,
            name_node: name_id,
        });
        try _.tree.setChildren(iface_id, kids.items);
        return iface_id;
    }

    fn parseTypeMember(*_): NodeId! {
        if (_.kind() == .SemicolonToken or _.kind() == .CommaToken) {
            * = _.advance();
            return NO_NODE;
        }
        const first_tok = _.peek();
        let mod_flags: u32 = ModifierFlags.None;
        if (_.kind() == .ReadonlyKeyword and _.peekAt(1).kind != .ColonToken and _.peekAt(1).kind != .QuestionToken) {
            mod_flags |= ModifierFlags.Readonly;
            * = _.advance();
        }

        // Index signature `[k: string]: T;`
        if (_.kind() == .OpenBracketToken and _.peekAt(2).kind == .ColonToken) {
            return try _.parseIndexSignature(first_tok.full_start, first_tok.start, mod_flags);
        }

        // Call signature `(a: T): R;` or `<T>(a: T): R;`
        if (_.kind() == .OpenParenToken or _.kind() == .LessThanToken) {
            let kids = std.ArrayListUnmanaged(NodeId).empty;
            defer kids.deinit(_.alloc);
            try _.parseTypeParameters(&kids);
            try _.parseParameters(&kids);
            let ret: NodeId = NO_NODE;
            if (_.eat(.ColonToken)) {
                ret = try _.parseType();
                if (ret != NO_NODE) try kids.append(_.alloc, ret);
            }
            if (!_.eat(.SemicolonToken)) * = _.eat(.CommaToken);
            const cs_id = try _.tree.addNode(AstNode{
                kind: .CallSignature,
                full_start: first_tok.full_start,
                start: first_tok.start,
                end: _.prevEnd(),
                type_node: ret,
            });
            try _.tree.setChildren(cs_id, kids.items);
            return cs_id;
        }

        // Construct signature `new (...): T;`
        if (_.kind() == .NewKeyword and (_.peekAt(1).kind == .OpenParenToken or _.peekAt(1).kind == .LessThanToken)) {
            * = _.advance();
            let kids = std.ArrayListUnmanaged(NodeId).empty;
            defer kids.deinit(_.alloc);
            try _.parseTypeParameters(&kids);
            try _.parseParameters(&kids);
            let ret: NodeId = NO_NODE;
            if (_.eat(.ColonToken)) {
                ret = try _.parseType();
                if (ret != NO_NODE) try kids.append(_.alloc, ret);
            }
            if (!_.eat(.SemicolonToken)) * = _.eat(.CommaToken);
            const cs_id = try _.tree.addNode(AstNode{
                kind: .ConstructSignature,
                full_start: first_tok.full_start,
                start: first_tok.start,
                end: _.prevEnd(),
                type_node: ret,
            });
            try _.tree.setChildren(cs_id, kids.items);
            return cs_id;
        }

        let kids = std.ArrayListUnmanaged(NodeId).empty;
        defer kids.deinit(_.alloc);
        const name_id = try _.parsePropertyName();
        try kids.append(_.alloc, name_id);

        let node_flags: u32 = NodeFlags.None;
        if (_.eat(.QuestionToken)) {
            node_flags |= NodeFlags.QuestionToken;
        }

        if (_.kind() == .OpenParenToken or _.kind() == .LessThanToken) {
            try _.parseTypeParameters(&kids);
            try _.parseParameters(&kids);
            let ret: NodeId = NO_NODE;
            if (_.eat(.ColonToken)) {
                ret = try _.parseType();
                if (ret != NO_NODE) try kids.append(_.alloc, ret);
            }
            if (!_.eat(.SemicolonToken)) * = _.eat(.CommaToken);
            const ms_id = try _.tree.addNode(AstNode{
                kind: .MethodSignature,
                full_start: first_tok.full_start,
                start: first_tok.start,
                end: _.prevEnd(),
                modifier_flags: mod_flags,
                node_flags: node_flags,
                name_node: name_id,
                type_node: ret,
            });
            try _.tree.setChildren(ms_id, kids.items);
            return ms_id;
        }

        let type_id: NodeId = NO_NODE;
        if (_.eat(.ColonToken)) {
            type_id = try _.parseType();
            if (type_id != NO_NODE) try kids.append(_.alloc, type_id);
        }
        if (!_.eat(.SemicolonToken)) * = _.eat(.CommaToken);

        const ps_id = try _.tree.addNode(AstNode{
            kind: .PropertySignature,
            full_start: first_tok.full_start,
            start: first_tok.start,
            end: _.prevEnd(),
            modifier_flags: mod_flags,
            node_flags: node_flags,
            name_node: name_id,
            type_node: type_id,
        });
        try _.tree.setChildren(ps_id, kids.items);
        return ps_id;
    }

    /// Parse `type Name<T> = Type;`.
    fn parseTypeAliasDeclaration(*_, full_start: usize, start: usize, mod_flags: u32): NodeId! {
        * = _.advance(); // `type`
        let kids = std.ArrayListUnmanaged(NodeId).empty;
        defer kids.deinit(_.alloc);

        const name_id = try _.parseIdentifierNode();
        try kids.append(_.alloc, name_id);
        try _.parseTypeParameters(&kids);
        * = _.eat(.EqualsToken);
        const type_id = try _.parseType();
        if (type_id != NO_NODE) try kids.append(_.alloc, type_id);
        _.eatSemicolon();

        const ta_id = try _.tree.addNode(AstNode{
            kind: .TypeAliasDeclaration,
            full_start: full_start,
            start: start,
            end: _.prevEnd(),
            modifier_flags: mod_flags,
            name_node: name_id,
            type_node: type_id,
        });
        try _.tree.setChildren(ta_id, kids.items);
        return ta_id;
    }

    /// Parse `[const] enum Name { A = 1, B = "x" }`.
    fn parseEnumDeclaration(*_, full_start: usize, start: usize, mod_flags: u32): NodeId! {
        * = _.advance(); // `enum`
        let kids = std.ArrayListUnmanaged(NodeId).empty;
        defer kids.deinit(_.alloc);

        const name_id = try _.parseIdentifierNode();
        try kids.append(_.alloc, name_id);

        if (_.eat(.OpenBraceToken)) {
            while (!_.isEof() and _.kind() != .CloseBraceToken) {
                const m_tok = _.peek();
                const m_name = try _.parsePropertyName();
                let init_id: NodeId = NO_NODE;
                if (_.eat(.EqualsToken)) {
                    init_id = try _.parseAssignmentExpression();
                }
                const em_id = try _.tree.addNode(AstNode{
                    kind: .EnumMember,
                    full_start: m_tok.full_start,
                    start: m_tok.start,
                    end: _.prevEnd(),
                    name_node: m_name,
                    extra_node: init_id,
                });
                if (init_id != NO_NODE) {
                    try _.tree.setChild2(em_id, m_name, init_id );
                } else {
                    try _.tree.setChild1(em_id, m_name);
                }
                try kids.append(_.alloc, em_id);
                if (!_.eat(.CommaToken)) break;
            }
            * = _.eat(.CloseBraceToken);
        }

        const en_id = try _.tree.addNode(AstNode{
            kind: .EnumDeclaration,
            full_start: full_start,
            start: start,
            end: _.prevEnd(),
            modifier_flags: mod_flags,
            name_node: name_id,
        });
        try _.tree.setChildren(en_id, kids.items);
        return en_id;
    }

    /// Parse `namespace Foo { ... }` / `module "foo" { ... }`.
    fn parseModuleDeclaration(*_, full_start: usize, start: usize, mod_flags: u32): NodeId! {
        const kw = _.advance(); // `namespace` or `module`
        let node_flags: u32 = if (kw.kind == .NamespaceKeyword) NodeFlags.Namespace else NodeFlags.None;
        let kids = std.ArrayListUnmanaged(NodeId).empty;
        defer kids.deinit(_.alloc);

        let name_id: NodeId = NO_NODE;
        if (_.kind() == .StringLiteral) {
            const s_tok = _.advance();
            name_id = try _.makeTokenNode(s_tok);
            try kids.append(_.alloc, name_id);
        } else {
            name_id = try _.parseIdentifierNode();
            try kids.append(_.alloc, name_id);
            while (_.eat(.DotToken)) {
                const sub = try _.parseIdentifierNode();
                try kids.append(_.alloc, sub);
            }
        }

        if (_.eat(.OpenBraceToken)) {
            const blk_start = _.prevEnd();
            let body_stmts = std.ArrayListUnmanaged(NodeId).empty;
            defer body_stmts.deinit(_.alloc);
            while (!_.isEof() and _.kind() != .CloseBraceToken) {
                const before = _.idx;
                const st = try _.parseStatement();
                if (st != NO_NODE) try body_stmts.append(_.alloc, st);
                if (_.idx == before and !_.isEof()) * = _.advance();
            }
            * = _.eat(.CloseBraceToken);
            const mb_id = try _.tree.addNode(AstNode{
                kind: .ModuleBlock,
                full_start: blk_start,
                start: blk_start,
                end: _.prevEnd(),
            });
            try _.tree.setChildren(mb_id, body_stmts.items);
            try kids.append(_.alloc, mb_id);
        } else {
            _.eatSemicolon();
        }

        const mod_id = try _.tree.addNode(AstNode{
            kind: .ModuleDeclaration,
            full_start: full_start,
            start: start,
            end: _.prevEnd(),
            modifier_flags: mod_flags,
            node_flags: node_flags,
            name_node: name_id,
        });
        try _.tree.setChildren(mod_id, kids.items);
        return mod_id;
    }

    /// Parse `const/let/var a: T = 1, b = 2;`.
    fn parseVariableStatement(*_, full_start: usize, start: usize, mod_flags: u32, decorators: []const NodeId): NodeId! {
        * = decorators;
        const list_id = try _.parseVariableDeclarationList();
        _.eatSemicolon();
        const vs_id = try _.tree.addNode(AstNode{
            kind: .VariableStatement,
            full_start: full_start,
            start: start,
            end: _.prevEnd(),
            modifier_flags: mod_flags,
            extra_node: list_id,
        });
        if (list_id != NO_NODE) {
            try _.tree.setChild1(vs_id, list_id);
        }
        return vs_id;
    }

    fn parseVariableDeclarationList(*_): NodeId! {
        const kw_tok = _.advance(); // `const` / `let` / `var`
        let list_flags: u32 = NodeFlags.None;
        if (kw_tok.kind == .ConstKeyword) list_flags |= NodeFlags.Const;
        if (kw_tok.kind == .LetKeyword) list_flags |= NodeFlags.Let;

        let decls = std.ArrayListUnmanaged(NodeId).empty;
        defer decls.deinit(_.alloc);

        while (!_.isEof()) {
            const d_tok = _.peek();
            let d_kids = std.ArrayListUnmanaged(NodeId).empty;
            defer d_kids.deinit(_.alloc);

            const name_id = try _.parseBindingName();
            if (name_id != NO_NODE) try d_kids.append(_.alloc, name_id);

            let d_flags: u32 = NodeFlags.None;
            if (_.eat(.ExclamationToken)) {
                d_flags |= NodeFlags.ExclamationToken;
            }

            let type_id: NodeId = NO_NODE;
            if (_.eat(.ColonToken)) {
                type_id = try _.parseType();
                if (type_id != NO_NODE) try d_kids.append(_.alloc, type_id);
            }

            let init_id: NodeId = NO_NODE;
            if (_.eat(.EqualsToken)) {
                init_id = try _.parseAssignmentExpression();
                if (init_id != NO_NODE) try d_kids.append(_.alloc, init_id);
            }

            const vd_id = try _.tree.addNode(AstNode{
                kind: .VariableDeclaration,
                full_start: d_tok.full_start,
                start: d_tok.start,
                end: _.prevEnd(),
                node_flags: d_flags,
                name_node: name_id,
                type_node: type_id,
                extra_node: init_id,
            });
            try _.tree.setChildren(vd_id, d_kids.items);
            try decls.append(_.alloc, vd_id);

            if (!_.eat(.CommaToken)) break;
        }

        const vdl_id = try _.tree.addNode(AstNode{
            kind: .VariableDeclarationList,
            full_start: kw_tok.full_start,
            start: kw_tok.start,
            end: _.prevEnd(),
            node_flags: list_flags,
        });
        try _.tree.setChildren(vdl_id, decls.items);
        return vdl_id;
    }

    /// Parse `{ stmt1; stmt2; }`.
    fn parseBlock(*_): NodeId! {
        const open_tok = _.advance(); // `{`
        let stmts = std.ArrayListUnmanaged(NodeId).empty;
        defer stmts.deinit(_.alloc);

        while (!_.isEof() and _.kind() != .CloseBraceToken) {
            const before = _.idx;
            const st = try _.parseStatement();
            if (st != NO_NODE) try stmts.append(_.alloc, st);
            if (_.idx == before and !_.isEof()) * = _.advance();
        }
        * = _.eat(.CloseBraceToken);

        const blk_id = try _.tree.addNode(AstNode{
            kind: .Block,
            full_start: open_tok.full_start,
            start: open_tok.start,
            end: _.prevEnd(),
        });
        try _.tree.setChildren(blk_id, stmts.items);
        return blk_id;
    }

    fn parseIfStatement(*_): NodeId! {
        const kw = _.advance(); // `if`
        let kids = std.ArrayListUnmanaged(NodeId).empty;
        defer kids.deinit(_.alloc);
        * = _.eat(.OpenParenToken);
        const cond = try _.parseExpression();
        if (cond != NO_NODE) try kids.append(_.alloc, cond);
        * = _.eat(.CloseParenToken);
        const then_st = try _.parseStatement();
        if (then_st != NO_NODE) try kids.append(_.alloc, then_st);
        let else_st: NodeId = NO_NODE;
        if (_.eat(.ElseKeyword)) {
            else_st = try _.parseStatement();
            if (else_st != NO_NODE) try kids.append(_.alloc, else_st);
        }
        const id = try _.tree.addNode(AstNode{
            kind: .IfStatement,
            full_start: kw.full_start,
            start: kw.start,
            end: _.prevEnd(),
            aux_node: cond,
            extra_node: then_st,
        });
        try _.tree.setChildren(id, kids.items);
        return id;
    }

    fn parseWhileStatement(*_): NodeId! {
        const kw = _.advance();
        let kids = std.ArrayListUnmanaged(NodeId).empty;
        defer kids.deinit(_.alloc);
        * = _.eat(.OpenParenToken);
        const cond = try _.parseExpression();
        if (cond != NO_NODE) try kids.append(_.alloc, cond);
        * = _.eat(.CloseParenToken);
        const body = try _.parseStatement();
        if (body != NO_NODE) try kids.append(_.alloc, body);
        const id = try _.tree.addNode(AstNode{
            kind: .WhileStatement,
            full_start: kw.full_start,
            start: kw.start,
            end: _.prevEnd(),
            aux_node: cond,
            extra_node: body,
        });
        try _.tree.setChildren(id, kids.items);
        return id;
    }

    fn parseDoStatement(*_): NodeId! {
        const kw = _.advance();
        let kids = std.ArrayListUnmanaged(NodeId).empty;
        defer kids.deinit(_.alloc);
        const body = try _.parseStatement();
        if (body != NO_NODE) try kids.append(_.alloc, body);
        * = _.eat(.WhileKeyword);
        * = _.eat(.OpenParenToken);
        const cond = try _.parseExpression();
        if (cond != NO_NODE) try kids.append(_.alloc, cond);
        * = _.eat(.CloseParenToken);
        _.eatSemicolon();
        const id = try _.tree.addNode(AstNode{
            kind: .DoStatement,
            full_start: kw.full_start,
            start: kw.start,
            end: _.prevEnd(),
            aux_node: cond,
            extra_node: body,
        });
        try _.tree.setChildren(id, kids.items);
        return id;
    }

    fn parseForStatement(*_): NodeId! {
        const kw = _.advance(); // `for`
        * = _.eat(.AwaitKeyword);
        let kids = std.ArrayListUnmanaged(NodeId).empty;
        defer kids.deinit(_.alloc);
        let stmt_kind: SyntaxKind = .ForStatement;

        if (_.eat(.OpenParenToken)) {
            if (_.kind() == .VarKeyword or _.kind() == .LetKeyword or _.kind() == .ConstKeyword) {
                const vdl = try _.parseVariableDeclarationList();
                try kids.append(_.alloc, vdl);
            } else if (_.kind() != .SemicolonToken) {
                const init_e = try _.parseExpression();
                if (init_e != NO_NODE) try kids.append(_.alloc, init_e);
            }

            if (_.eat(.InKeyword)) {
                stmt_kind = .ForInStatement;
                const rhs = try _.parseExpression();
                if (rhs != NO_NODE) try kids.append(_.alloc, rhs);
            } else if (_.eat(.OfKeyword)) {
                stmt_kind = .ForOfStatement;
                const rhs = try _.parseExpression();
                if (rhs != NO_NODE) try kids.append(_.alloc, rhs);
            } else {
                * = _.eat(.SemicolonToken);
                if (_.kind() != .SemicolonToken and _.kind() != .CloseParenToken) {
                    const cond = try _.parseExpression();
                    if (cond != NO_NODE) try kids.append(_.alloc, cond);
                }
                * = _.eat(.SemicolonToken);
                if (_.kind() != .CloseParenToken) {
                    const incr = try _.parseExpression();
                    if (incr != NO_NODE) try kids.append(_.alloc, incr);
                }
            }
            * = _.eat(.CloseParenToken);
        }

        const body = try _.parseStatement();
        if (body != NO_NODE) try kids.append(_.alloc, body);
        const id = try _.tree.addNode(AstNode{
            kind: stmt_kind,
            full_start: kw.full_start,
            start: kw.start,
            end: _.prevEnd(),
            extra_node: body,
        });
        try _.tree.setChildren(id, kids.items);
        return id;
    }

    fn parseSwitchStatement(*_): NodeId! {
        const kw = _.advance();
        let kids = std.ArrayListUnmanaged(NodeId).empty;
        defer kids.deinit(_.alloc);
        * = _.eat(.OpenParenToken);
        const expr = try _.parseExpression();
        if (expr != NO_NODE) try kids.append(_.alloc, expr);
        * = _.eat(.CloseParenToken);
        if (_.eat(.OpenBraceToken)) {
            while (!_.isEof() and _.kind() != .CloseBraceToken) {
                const c_tok = _.peek();
                if (_.eat(.CaseKeyword)) {
                    const c_expr = try _.parseExpression();
                    * = _.eat(.ColonToken);
                    let c_kids = std.ArrayListUnmanaged(NodeId).empty;
                    defer c_kids.deinit(_.alloc);
                    if (c_expr != NO_NODE) try c_kids.append(_.alloc, c_expr);
                    while (!_.isEof() and _.kind() != .CaseKeyword and _.kind() != .DefaultKeyword and _.kind() != .CloseBraceToken) {
                        const st = try _.parseStatement();
                        if (st != NO_NODE) try c_kids.append(_.alloc, st);
                    }
                    const cid = try _.tree.addNode(AstNode{ kind: .CaseClause, full_start: c_tok.full_start, start: c_tok.start, end: _.prevEnd() });
                    try _.tree.setChildren(cid, c_kids.items);
                    try kids.append(_.alloc, cid);
                } else if (_.eat(.DefaultKeyword)) {
                    * = _.eat(.ColonToken);
                    let c_kids = std.ArrayListUnmanaged(NodeId).empty;
                    defer c_kids.deinit(_.alloc);
                    while (!_.isEof() and _.kind() != .CaseKeyword and _.kind() != .DefaultKeyword and _.kind() != .CloseBraceToken) {
                        const st = try _.parseStatement();
                        if (st != NO_NODE) try c_kids.append(_.alloc, st);
                    }
                    const cid = try _.tree.addNode(AstNode{ kind: .DefaultClause, full_start: c_tok.full_start, start: c_tok.start, end: _.prevEnd() });
                    try _.tree.setChildren(cid, c_kids.items);
                    try kids.append(_.alloc, cid);
                } else {
                    * = _.advance();
                }
            }
            * = _.eat(.CloseBraceToken);
        }
        const id = try _.tree.addNode(AstNode{
            kind: .SwitchStatement,
            full_start: kw.full_start,
            start: kw.start,
            end: _.prevEnd(),
            aux_node: expr,
        });
        try _.tree.setChildren(id, kids.items);
        return id;
    }

    fn parseTryStatement(*_): NodeId! {
        const kw = _.advance();
        let kids = std.ArrayListUnmanaged(NodeId).empty;
        defer kids.deinit(_.alloc);
        const try_blk = try _.parseBlock();
        try kids.append(_.alloc, try_blk);
        if (_.kind() == .CatchKeyword) {
            const c_tok = _.advance();
            let c_kids = std.ArrayListUnmanaged(NodeId).empty;
            defer c_kids.deinit(_.alloc);
            if (_.eat(.OpenParenToken)) {
                const err_name = try _.parseBindingName();
                if (err_name != NO_NODE) try c_kids.append(_.alloc, err_name);
                if (_.eat(.ColonToken)) {
                    const t = try _.parseType();
                    if (t != NO_NODE) try c_kids.append(_.alloc, t);
                }
                * = _.eat(.CloseParenToken);
            }
            const c_blk = try _.parseBlock();
            try c_kids.append(_.alloc, c_blk);
            const cid = try _.tree.addNode(AstNode{ kind: .CatchClause, full_start: c_tok.full_start, start: c_tok.start, end: _.prevEnd(), extra_node: c_blk });
            try _.tree.setChildren(cid, c_kids.items);
            try kids.append(_.alloc, cid);
        }
        if (_.eat(.FinallyKeyword)) {
            const f_blk = try _.parseBlock();
            try kids.append(_.alloc, f_blk);
        }
        const id = try _.tree.addNode(AstNode{
            kind: .TryStatement,
            full_start: kw.full_start,
            start: kw.start,
            end: _.prevEnd(),
        });
        try _.tree.setChildren(id, kids.items);
        return id;
    }

    fn parseReturnStatement(*_): NodeId! {
        const kw = _.advance();
        let expr_id: NodeId = NO_NODE;
        if (!_.isEof() and _.kind() != .SemicolonToken and _.kind() != .CloseBraceToken and !_.peek().hasPrecedingLineBreak()) {
            expr_id = try _.parseExpression();
        }
        _.eatSemicolon();
        const id = try _.tree.addNode(AstNode{
            kind: .ReturnStatement,
            full_start: kw.full_start,
            start: kw.start,
            end: _.prevEnd(),
            extra_node: expr_id,
        });
        if (expr_id != NO_NODE) try _.tree.setChild1(id, expr_id);
        return id;
    }

    fn parseThrowStatement(*_): NodeId! {
        const kw = _.advance();
        const expr_id = try _.parseExpression();
        _.eatSemicolon();
        const id = try _.tree.addNode(AstNode{
            kind: .ThrowStatement,
            full_start: kw.full_start,
            start: kw.start,
            end: _.prevEnd(),
            extra_node: expr_id,
        });
        if (expr_id != NO_NODE) try _.tree.setChild1(id, expr_id);
        return id;
    }

    fn parseBreakOrContinue(*_, k: SyntaxKind): NodeId! {
        const kw = _.advance();
        let label_id: NodeId = NO_NODE;
        if (_.kind() == .Identifier and !_.peek().hasPrecedingLineBreak()) {
            label_id = try _.parseIdentifierNode();
        }
        _.eatSemicolon();
        const id = try _.tree.addNode(AstNode{
            kind: k,
            full_start: kw.full_start,
            start: kw.start,
            end: _.prevEnd(),
            name_node: label_id,
        });
        if (label_id != NO_NODE) try _.tree.setChild1(id, label_id);
        return id;
    }

    fn parseSimpleKeywordStatement(*_, k: SyntaxKind): NodeId! {
        const kw = _.advance();
        _.eatSemicolon();
        return try _.tree.addNode(AstNode{
            kind: k,
            full_start: kw.full_start,
            start: kw.start,
            end: _.prevEnd(),
        });
    }

    fn parseExpressionStatement(*_): NodeId! {
        const first = _.peek();
        const expr = try _.parseExpression();
        _.eatSemicolon();
        const id = try _.tree.addNode(AstNode{
            kind: .ExpressionStatement,
            full_start: first.full_start,
            start: first.start,
            end: _.prevEnd(),
            extra_node: expr,
        });
        if (expr != NO_NODE) try _.tree.setChild1(id, expr);
        return id;
    }

    // ==================== Expressions (Pratt Precedence) ====================

    pub fn parseExpression(*_): NodeId! {
        return try _.parseAssignmentExpression();
    }

    pub fn parseAssignmentExpression(*_): NodeId! {
        return try _.parseBinaryExpression(1);
    }

    fn parseBinaryExpression(*_, min_prec: u8): NodeId! {
        let left = try _.parseUnaryExpression();
        if (left == NO_NODE) return NO_NODE;

        while (!_.isEof()) {
            // `as Type` / `satisfies Type`
            if (_.kind() == .AsKeyword or _.kind() == .SatisfiesKeyword) {
                const op_tok = _.advance();
                const ty = try _.parseType();
                const ln = _.tree.nodes.items[left];
                const expr_kind: SyntaxKind = if (op_tok.kind == .AsKeyword) .AsExpression else .SatisfiesExpression;
                const new_id = try _.tree.addNode(AstNode{
                    kind: expr_kind,
                    full_start: ln.full_start,
                    start: ln.start,
                    end: _.prevEnd(),
                    aux_node: left,
                    type_node: ty,
                });
                if (ty != NO_NODE) {
                    try _.tree.setChild2(new_id, left, ty );
                } else {
                    try _.tree.setChild1(new_id, left);
                }
                left = new_id;
                continue;
            }

            // Ternary `cond ? a : b`
            if (_.kind() == .QuestionToken and min_prec <= 3) {
                * = _.advance();
                const when_true = try _.parseAssignmentExpression();
                * = _.eat(.ColonToken);
                const when_false = try _.parseAssignmentExpression();
                const ln = _.tree.nodes.items[left];
                const cond_id = try _.tree.addNode(AstNode{
                    kind: .ConditionalExpression,
                    full_start: ln.full_start,
                    start: ln.start,
                    end: _.prevEnd(),
                    aux_node: left,
                    extra_node: when_true,
                });
                let ck = std.ArrayListUnmanaged(NodeId).empty;
                defer ck.deinit(_.alloc);
                try ck.append(_.alloc, left);
                if (when_true != NO_NODE) try ck.append(_.alloc, when_true);
                if (when_false != NO_NODE) try ck.append(_.alloc, when_false);
                try _.tree.setChildren(cond_id, ck.items);
                left = cond_id;
                continue;
            }

            const op_kind = _.kind();
            const prec = getBinaryOperatorPrecedence(op_kind);
            if (prec == 0 or prec < min_prec) break;

            * = _.advance();
            const next_min: u8 = if (isRightAssociativeOperator(op_kind)) prec else (prec + 1);
            const right = try _.parseBinaryExpression(next_min);
            const ln = _.tree.nodes.items[left];
            const bin_id = try _.tree.addNode(AstNode{
                kind: .BinaryExpression,
                full_start: ln.full_start,
                start: ln.start,
                end: _.prevEnd(),
                aux_node: left,
                extra_node: right,
                operator_kind: op_kind,
            });
            if (right != NO_NODE) {
                try _.tree.setChild2(bin_id, left, right );
            } else {
                try _.tree.setChild1(bin_id, left);
            }
            left = bin_id;
        }
        return left;
    }

    fn parseUnaryExpression(*_): NodeId! {
        const tok = _.peek();
        if (isPrefixUnaryOperator(tok.kind)) {
            * = _.advance();
            const operand = try _.parseUnaryExpression();
            const id = try _.tree.addNode(AstNode{
                kind: .PrefixUnaryExpression,
                full_start: tok.full_start,
                start: tok.start,
                end: _.prevEnd(),
                extra_node: operand,
                operator_kind: tok.kind,
            });
            if (operand != NO_NODE) try _.tree.setChild1(id, operand);
            return id;
        }
        if (tok.kind == .TypeOfKeyword or tok.kind == .VoidKeyword or tok.kind == .DeleteKeyword or tok.kind == .AwaitKeyword) {
            * = _.advance();
            const operand = try _.parseUnaryExpression();
            const k: SyntaxKind = switch (tok.kind) {
                .TypeOfKeyword => .TypeOfExpression,
                .VoidKeyword => .VoidExpression,
                .DeleteKeyword => .DeleteExpression,
                else => .AwaitExpression,
            };
            const id = try _.tree.addNode(AstNode{
                kind: k,
                full_start: tok.full_start,
                start: tok.start,
                end: _.prevEnd(),
                extra_node: operand,
            });
            if (operand != NO_NODE) try _.tree.setChild1(id, operand);
            return id;
        }
        if (tok.kind == .NewKeyword) {
            return try _.parseNewExpression();
        }
        return try _.parsePostfixExpression();
    }

    fn parseNewExpression(*_): NodeId! {
        const kw = _.advance(); // `new`
        const callee = try _.parsePrimaryExpression();
        let kids = std.ArrayListUnmanaged(NodeId).empty;
        defer kids.deinit(_.alloc);
        if (callee != NO_NODE) try kids.append(_.alloc, callee);
        if (_.kind() == .OpenParenToken) {
            try _.parseArgumentList(&kids);
        }
        const id = try _.tree.addNode(AstNode{
            kind: .NewExpression,
            full_start: kw.full_start,
            start: kw.start,
            end: _.prevEnd(),
            aux_node: callee,
        });
        try _.tree.setChildren(id, kids.items);
        return id;
    }

    fn parsePostfixExpression(*_): NodeId! {
        let expr = try _.parseLeftHandSideExpression();
        if (expr == NO_NODE) return NO_NODE;

        if (!_.peek().hasPrecedingLineBreak() and isPostfixUnaryOperator(_.kind())) {
            const op = _.advance();
            const en = _.tree.nodes.items[expr];
            const id = try _.tree.addNode(AstNode{
                kind: .PostfixUnaryExpression,
                full_start: en.full_start,
                start: en.start,
                end: op.end,
                aux_node: expr,
                operator_kind: op.kind,
            });
            try _.tree.setChild1(id, expr);
            return id;
        }
        return expr;
    }

    fn parseLeftHandSideExpression(*_): NodeId! {
        let expr = try _.parsePrimaryExpression();
        if (expr == NO_NODE) return NO_NODE;

        while (!_.isEof()) {
            const k = _.kind();
            if (k == .DotToken or k == .QuestionDotToken) {
                const op = _.advance();
                const prop = try _.parseIdentifierNode();
                const en = _.tree.nodes.items[expr];
                const id = try _.tree.addNode(AstNode{
                    kind: .PropertyAccessExpression,
                    full_start: en.full_start,
                    start: en.start,
                    end: _.prevEnd(),
                    node_flags: if (op.kind == .QuestionDotToken) NodeFlags.OptionalChain else NodeFlags.None,
                    aux_node: expr,
                    name_node: prop,
                });
                try _.tree.setChild2(id, expr, prop );
                expr = id;
            } else if (k == .OpenBracketToken) {
                * = _.advance();
                const arg = try _.parseExpression();
                * = _.eat(.CloseBracketToken);
                const en = _.tree.nodes.items[expr];
                const id = try _.tree.addNode(AstNode{
                    kind: .ElementAccessExpression,
                    full_start: en.full_start,
                    start: en.start,
                    end: _.prevEnd(),
                    aux_node: expr,
                    extra_node: arg,
                });
                if (arg != NO_NODE) {
                    try _.tree.setChild2(id, expr, arg );
                } else {
                    try _.tree.setChild1(id, expr);
                }
                expr = id;
            } else if (k == .OpenParenToken) {
                let kids = std.ArrayListUnmanaged(NodeId).empty;
                defer kids.deinit(_.alloc);
                try kids.append(_.alloc, expr);
                try _.parseArgumentList(&kids);
                const en = _.tree.nodes.items[expr];
                const id = try _.tree.addNode(AstNode{
                    kind: .CallExpression,
                    full_start: en.full_start,
                    start: en.start,
                    end: _.prevEnd(),
                    aux_node: expr,
                });
                try _.tree.setChildren(id, kids.items);
                expr = id;
            } else if (k == .ExclamationToken and !_.peek().hasPrecedingLineBreak()) {
                * = _.advance();
                const en = _.tree.nodes.items[expr];
                const id = try _.tree.addNode(AstNode{
                    kind: .NonNullExpression,
                    full_start: en.full_start,
                    start: en.start,
                    end: _.prevEnd(),
                    aux_node: expr,
                });
                try _.tree.setChild1(id, expr);
                expr = id;
            } else {
                break;
            }
        }
        return expr;
    }

    fn parseArgumentList(*_, out: *std.ArrayListUnmanaged(NodeId)): !void {
        if (!_.eat(.OpenParenToken)) return;
        while (!_.isEof() and _.kind() != .CloseParenToken) {
            if (_.kind() == .DotDotDotToken) {
                const sp_tok = _.advance();
                const inner = try _.parseAssignmentExpression();
                const sp_id = try _.tree.addNode(AstNode{
                    kind: .SpreadElement,
                    full_start: sp_tok.full_start,
                    start: sp_tok.start,
                    end: _.prevEnd(),
                    extra_node: inner,
                });
                if (inner != NO_NODE) try _.tree.setChild1(sp_id, inner);
                try out.append(_.alloc, sp_id);
            } else {
                const arg = try _.parseAssignmentExpression();
                if (arg != NO_NODE) try out.append(_.alloc, arg);
            }
            if (!_.eat(.CommaToken)) break;
        }
        * = _.eat(.CloseParenToken);
    }

    fn looksLikeArrowFunction(): bool {
        let i = _.idx;
        if (i < _.tokens.len and _.tokens[i].kind == .AsyncKeyword) i += 1;
        if (i < _.tokens.len and isIdentifierOrKeyword(_.tokens[i].kind)) {
            return i + 1 < _.tokens.len and _.tokens[i + 1].kind == .EqualsGreaterThanToken;
        }
        if (i < _.tokens.len and _.tokens[i].kind == .OpenParenToken) {
            const after = _.skipBalancedTokens(i, .OpenParenToken, .CloseParenToken);
            if (after < _.tokens.len) {
                if (_.tokens[after].kind == .EqualsGreaterThanToken) return true;
                if (_.tokens[after].kind == .ColonToken) {
                    // Look ahead for `=>` before `{` or `;`
                    let j = after + 1;
                    while (j < _.tokens.len and j < after + 24) {
                        const k = _.tokens[j].kind;
                        if (k == .EqualsGreaterThanToken) return true;
                        if (k == .SemicolonToken or k == .CloseBraceToken) return false;
                        j += 1;
                    }
                }
            }
        }
        return false;
    }

    fn parseArrowFunction(*_): NodeId! {
        const first = _.peek();
        let mod_flags: u32 = ModifierFlags.None;
        if (_.eat(.AsyncKeyword)) {
            mod_flags |= ModifierFlags.Async;
        }
        let kids = std.ArrayListUnmanaged(NodeId).empty;
        defer kids.deinit(_.alloc);

        if (_.kind() == .OpenParenToken) {
            try _.parseParameters(&kids);
        } else {
            const p_tok = _.peek();
            const nid = try _.parseIdentifierNode();
            const pid = try _.tree.addNode(AstNode{
                kind: .Parameter,
                full_start: p_tok.full_start,
                start: p_tok.start,
                end: _.prevEnd(),
                name_node: nid,
            });
            try _.tree.setChild1(pid, nid);
            try kids.append(_.alloc, pid);
        }

        let ret_type: NodeId = NO_NODE;
        if (_.eat(.ColonToken)) {
            ret_type = try _.parseType();
            if (ret_type != NO_NODE) try kids.append(_.alloc, ret_type);
        }
        * = _.eat(.EqualsGreaterThanToken);

        const body = if (_.kind() == .OpenBraceToken) try _.parseBlock() else try _.parseAssignmentExpression();
        if (body != NO_NODE) try kids.append(_.alloc, body);

        const id = try _.tree.addNode(AstNode{
            kind: .ArrowFunction,
            full_start: first.full_start,
            start: first.start,
            end: _.prevEnd(),
            modifier_flags: mod_flags,
            type_node: ret_type,
            extra_node: body,
        });
        try _.tree.setChildren(id, kids.items);
        return id;
    }

    fn parsePrimaryExpression(*_): NodeId! {
        if (_.looksLikeArrowFunction()) {
            return try _.parseArrowFunction();
        }
        const tok = _.peek();
        switch (tok.kind) {
            .NumericLiteral,
            .BigIntLiteral,
            .StringLiteral,
            .NoSubstitutionTemplateLiteral,
            .TrueKeyword,
            .FalseKeyword,
            .NullKeyword,
            .ThisKeyword,
            .SuperKeyword,
            => {
                * = _.advance();
                return try _.makeTokenNode(tok);
            },
            .TemplateHead => return try _.parseTemplateExpression(),
            .OpenParenToken => {
                * = _.advance();
                const inner = try _.parseExpression();
                * = _.eat(.CloseParenToken);
                const id = try _.tree.addNode(AstNode{
                    kind: .ParenthesizedExpression,
                    full_start: tok.full_start,
                    start: tok.start,
                    end: _.prevEnd(),
                    extra_node: inner,
                });
                if (inner != NO_NODE) try _.tree.setChild1(id, inner);
                return id;
            },
            .OpenBracketToken => return try _.parseArrayLiteral(),
            .OpenBraceToken => return try _.parseObjectLiteral(),
            .FunctionKeyword => return try _.parseFunctionDeclaration(tok.full_start, tok.start, ModifierFlags.None, []),
            else => {
                if (isIdentifierOrKeyword(tok.kind)) {
                    return try _.parseIdentifierNode();
                }
                return NO_NODE;
            },
        }
    }

    fn parseTemplateExpression(*_): NodeId! {
        const head = _.advance();
        let kids = std.ArrayListUnmanaged(NodeId).empty;
        defer kids.deinit(_.alloc);
        const head_id = try _.makeTokenNode(head);
        try kids.append(_.alloc, head_id);

        while (!_.isEof()) {
            const expr = try _.parseExpression();
            if (expr != NO_NODE) try kids.append(_.alloc, expr);
            if (_.kind() == .TemplateMiddle) {
                const mid = _.advance();
                try kids.append(_.alloc, try _.makeTokenNode(mid));
            } else if (_.kind() == .TemplateTail) {
                const tail = _.advance();
                try kids.append(_.alloc, try _.makeTokenNode(tail));
                break;
            } else {
                break;
            }
        }
        const id = try _.tree.addNode(AstNode{
            kind: .TemplateExpression,
            full_start: head.full_start,
            start: head.start,
            end: _.prevEnd(),
        });
        try _.tree.setChildren(id, kids.items);
        return id;
    }

    fn parseArrayLiteral(*_): NodeId! {
        const open_tok = _.advance(); // `[`
        let kids = std.ArrayListUnmanaged(NodeId).empty;
        defer kids.deinit(_.alloc);
        while (!_.isEof() and _.kind() != .CloseBracketToken) {
            if (_.kind() == .CommaToken) {
                * = _.advance();
                continue;
            }
            if (_.kind() == .DotDotDotToken) {
                const sp = _.advance();
                const inner = try _.parseAssignmentExpression();
                const sp_id = try _.tree.addNode(AstNode{ kind: .SpreadElement, full_start: sp.full_start, start: sp.start, end: _.prevEnd(), extra_node: inner });
                if (inner != NO_NODE) try _.tree.setChild1(sp_id, inner);
                try kids.append(_.alloc, sp_id);
            } else {
                const el = try _.parseAssignmentExpression();
                if (el != NO_NODE) try kids.append(_.alloc, el);
            }
            if (!_.eat(.CommaToken)) break;
        }
        * = _.eat(.CloseBracketToken);
        const id = try _.tree.addNode(AstNode{
            kind: .ArrayLiteralExpression,
            full_start: open_tok.full_start,
            start: open_tok.start,
            end: _.prevEnd(),
        });
        try _.tree.setChildren(id, kids.items);
        return id;
    }

    fn parseObjectLiteral(*_): NodeId! {
        const open_tok = _.advance(); // `{`
        let kids = std.ArrayListUnmanaged(NodeId).empty;
        defer kids.deinit(_.alloc);
        while (!_.isEof() and _.kind() != .CloseBraceToken) {
            const p_tok = _.peek();
            if (_.kind() == .DotDotDotToken) {
                * = _.advance();
                const expr = try _.parseAssignmentExpression();
                const sp_id = try _.tree.addNode(AstNode{
                    kind: .SpreadAssignment,
                    full_start: p_tok.full_start,
                    start: p_tok.start,
                    end: _.prevEnd(),
                    extra_node: expr,
                });
                if (expr != NO_NODE) try _.tree.setChild1(sp_id, expr);
                try kids.append(_.alloc, sp_id);
            } else {
                const name_id = try _.parsePropertyName();
                if (_.eat(.ColonToken)) {
                    const val = try _.parseAssignmentExpression();
                    const pa_id = try _.tree.addNode(AstNode{
                        kind: .PropertyAssignment,
                        full_start: p_tok.full_start,
                        start: p_tok.start,
                        end: _.prevEnd(),
                        name_node: name_id,
                        extra_node: val,
                    });
                    if (val != NO_NODE) {
                        try _.tree.setChild2(pa_id, name_id, val );
                    } else {
                        try _.tree.setChild1(pa_id, name_id);
                    }
                    try kids.append(_.alloc, pa_id);
                } else {
                    const sh_id = try _.tree.addNode(AstNode{
                        kind: .ShorthandPropertyAssignment,
                        full_start: p_tok.full_start,
                        start: p_tok.start,
                        end: _.prevEnd(),
                        name_node: name_id,
                    });
                    try _.tree.setChild1(sh_id, name_id);
                    try kids.append(_.alloc, sh_id);
                }
            }
            if (!_.eat(.CommaToken)) break;
        }
        * = _.eat(.CloseBraceToken);
        const id = try _.tree.addNode(AstNode{
            kind: .ObjectLiteralExpression,
            full_start: open_tok.full_start,
            start: open_tok.start,
            end: _.prevEnd(),
        });
        try _.tree.setChildren(id, kids.items);
        return id;
    }

    // ==================== Type Nodes ====================

    pub fn parseType(*_): NodeId! {
        let cur = ParserCursor{
            alloc: _.alloc,
            tree: _.tree,
            tokens: _.tokens,
            idx: _.idx,
            depth: _.depth,
        };
        const res = try parseTypeNode(&cur);
        _.idx = cur.idx;
        return res;
    }
}
