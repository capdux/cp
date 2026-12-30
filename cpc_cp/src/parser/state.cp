// cpc_cp/src/parser/state.cp
// Shared Parser state, O(1) snapshot lookahead (error-preserving by construction),
// recursion/token limit guards, error recovery, and identifier helpers.
// Source parity: cpc/src/parser/mod.rs.
//
// Cross-module parser function contract (for parser/{types,pattern,primary,expr,stmt,decl,container}.cp):
//   types.cp:     parseType(p: *Parser): ParseError!TypeId
//                 parseGenericParams(p: *Parser): ParseError!IdRange
//                 parseGenericArgs(p: *Parser): ParseError!IdRange
//   pattern.cp:   parsePattern(p: *Parser): ParseError!PatternId
//   primary.cp:   parsePrimary(p: *Parser): ParseError!ExprId
//                 isMatchExprAfterKw(p: *Parser, kw_span: Span): bool
//                 isMatchExprAtCurrent(p: *Parser): bool
//                 isAsyncParenArrow(p: *Parser): bool
//   expr.cp:      parseExpr(p: *Parser): ParseError!ExprId
//                 parseExprMinPrec(p: *Parser, min_prec: u8): ParseError!ExprId
//                 parseAssignExpr(p: *Parser): ParseError!ExprId
//   stmt.cp:      parseBlock(p: *Parser): ParseError!BlockStmt
//                 parseStmt(p: *Parser): ParseError!StmtId
//                 parseVarDecl(p: *Parser, is_const: bool, is_pub: bool, is_threadlocal: bool, is_var: bool, start_span: Span): ParseError!VarDeclId
//   decl.cp:      parseModule(p: *Parser): ParseError!Module
//                 parseModuleWithRecovery(p: *Parser): RaiiColError!Module
//                 parseModuleItem(p: *Parser, out_items: *ManagedVec<ModuleItemId>): ParseError!void
//                 parseMetaItems(p: *Parser): ParseError!IdRange
//                 parseFunction(p: *Parser, is_pub: bool, is_async: bool, is_static: bool, is_unsafe: bool, meta_range: IdRange, start_span: Span): ParseError!FuncId
//                 parseParams(p: *Parser): ParseError!IdRange
//   container.cp: parseClassOrStruct(p: *Parser, is_pub: bool, is_static: bool, is_struct: bool, is_union: bool, meta_range: IdRange, start_span: Span): ParseError!ClassId
//                 parseTraitDecl(p: *Parser, is_pub: bool, start_span: Span): ParseError!TraitDeclId
//                 parseImplDecl(p: *Parser, start_span: Span): ParseError!ImplDeclId
//                 parseInterfaceDecl(p: *Parser, is_pub: bool, start_span: Span): ParseError!InterfaceId

import std from "std";
import { OwnedBytes, ManagedVec, RaiiColError } from "cap:col";
import { Span, NO_NODE } from "../span.cp";
import { Token, TokenKind, tokenKindName, isContextualIdent } from "../token.cp";
import { DiagnosticBag, Severity } from "../diagnostic.cp";
import { CompilerLimits, LimitKind, emitLimitDiagnostic } from "../limits.cp";
import { StrRef, Ident } from "../ast.cp";
import { AstPool } from "../ast_pool.cp";

pub err ParseError {
    SyntaxError,
    LimitExceeded,
    EndOfInput,
    OutOfMemory,
}

/// Zero-allocation O(1) parser lookahead snapshot.
/// Restoring a snapshot NEVER mutates `diags`, eliminating silent error-wiping by construction.
pub struct ParserSnapshot {
    pub pos: usize = 0,
    pub prev_token_end: u32 = 0,
    pub in_match_guard: bool = false,
    pub in_pipeline_rhs: u32 = 0,
    pub in_switch_arm: u32 = 0,
    pub in_paren_pattern: u32 = 0,
    pub suppress_errors: bool = false,
}

pub struct Parser {
    pub alloc: std.mem.Allocator,
    pub source: []const u8,
    pub tokens: []const Token,
    pub lex_pool: []const u8,
    pub pos: usize = 0,
    pub prev_token_end: u32 = 0,
    pub pool: *AstPool,
    pub diags: *DiagnosticBag,
    pub limits: CompilerLimits,
    pub in_match_guard: bool = false,
    pub in_pipeline_rhs: u32 = 0,
    pub in_switch_arm: u32 = 0,
    pub in_paren_pattern: u32 = 0,
    pub suppress_errors: bool = false,
    pub recursion_depth: u32 = 0,
    pub expr_depth: u32 = 0,
    pub type_depth: u32 = 0,
    pub stmt_depth: u32 = 0,
    pub token_count: usize = 0,

    pub static fn init(
        alloc: std.mem.Allocator,
        source: []const u8,
        tokens: []const Token,
        lex_pool: []const u8,
        pool: *AstPool,
        diags: *DiagnosticBag,
        limits: CompilerLimits,
    ): Parser {
        return Parser{
            alloc: alloc,
            source: source,
            tokens: tokens,
            lex_pool: lex_pool,
            pos: 0,
            prev_token_end: 0,
            pool: pool,
            diags: diags,
            limits: limits,
        };
    }

    pub fn save(&_): ParserSnapshot {
        return ParserSnapshot{
            pos: _.pos,
            prev_token_end: _.prev_token_end,
            in_match_guard: _.in_match_guard,
            in_pipeline_rhs: _.in_pipeline_rhs,
            in_switch_arm: _.in_switch_arm,
            in_paren_pattern: _.in_paren_pattern,
            suppress_errors: _.suppress_errors,
        };
    }

    pub fn restore(*_, snap: ParserSnapshot) {
        _.pos = snap.pos;
        _.prev_token_end = snap.prev_token_end;
        _.in_match_guard = snap.in_match_guard;
        _.in_pipeline_rhs = snap.in_pipeline_rhs;
        _.in_switch_arm = snap.in_switch_arm;
        _.in_paren_pattern = snap.in_paren_pattern;
        _.suppress_errors = snap.suppress_errors;
    }

    pub fn peek(&_): Token {
        if (_.pos >= _.tokens.len) {
            return Token.eof(_.source.len as u32);
        }
        return _.tokens[_.pos];
    }

    pub fn peekKind(&_): TokenKind {
        return _.peek().kind;
    }

    pub fn peekAt(&_, offset: usize): Token {
        const idx = _.pos + offset;
        if (idx >= _.tokens.len) {
            return Token.eof(_.source.len as u32);
        }
        return _.tokens[idx];
    }

    pub fn peekKindAt(&_, offset: usize): TokenKind {
        return _.peekAt(offset).kind;
    }

    pub fn peekSpan(&_): Span {
        return _.peek().span;
    }

    pub fn isAtEnd(&_): bool {
        if (_.pos >= _.tokens.len) return true;
        return _.tokens[_.pos].kind == TokenKind.Eof;
    }

    pub fn check(&_, kind: TokenKind): bool {
        return _.peekKind() == kind;
    }

    pub fn checkAt(&_, offset: usize, kind: TokenKind): bool {
        return _.peekKindAt(offset) == kind;
    }

    pub fn tokenText(&_, tok: Token): []const u8 {
        return tok.text(_.source, _.lex_pool);
    }

    pub fn internToken(*_, tok: Token): ParseError!StrRef {
        if (!tok.in_pool and tok.data_len > 0) {
            return StrRef.fromSource(tok.data_start, tok.data_len);
        }
        const txt = tok.text(_.source, _.lex_pool);
        if (txt.len == 0) {
            return StrRef.empty();
        }
        if (!tok.in_pool) {
            return StrRef.fromSource(tok.span.start, tok.span.len());
        }
        return _.pool.internStr(txt) catch return ParseError.OutOfMemory;
    }

    pub fn internSlice(*_, txt: []const u8): ParseError!StrRef {
        if (txt.len == 0) return StrRef.empty();
        return _.pool.internStr(txt) catch return ParseError.OutOfMemory;
    }

    pub fn bump(*_): ParseError!Token {
        if (_.isAtEnd()) {
            return ParseError.EndOfInput;
        }
        const tok = _.tokens[_.pos];
        _.pos += 1;
        _.prev_token_end = tok.span.end;
        _.token_count += 1;
        if (!_.suppress_errors and _.token_count > _.limits.max_tokens) {
            emitLimitDiagnostic(
                _.diags,
                LimitKind.Tokens,
                _.token_count,
                _.limits.max_tokens,
                tok.span,
            ) catch return ParseError.OutOfMemory;
            return ParseError.LimitExceeded;
        }
        return tok;
    }

    pub fn matchTok(*_, kind: TokenKind): bool {
        if (_.check(kind)) {
            if (!_.isAtEnd()) {
                _.prev_token_end = _.tokens[_.pos].span.end;
                _.pos += 1;
                _.token_count += 1;
            }
            return true;
        }
        return false;
    }

    pub fn expect(*_, expected: TokenKind): ParseError!Span {
        if (_.isAtEnd()) {
            _.emitEndOfInput()?;
            return ParseError.EndOfInput;
        }
        const tok = _.bump()?;
        if (tok.kind == expected) {
            return tok.span;
        }
        _.emitExpected(expected, tok.kind, tok.span)?;
        return ParseError.SyntaxError;
    }

    // --- Recursion & Depth Guards ---

    pub fn enterExpr(*_): ParseError!u32 {
        const next = (_.expr_depth as usize) + 1;
        if (next > _.limits.max_expr_depth) {
            if (!_.suppress_errors) {
                emitLimitDiagnostic(_.diags, LimitKind.ExprDepth, next, _.limits.max_expr_depth, _.peekSpan()) catch return ParseError.OutOfMemory;
            }
            return ParseError.LimitExceeded;
        }
        _.expr_depth = next as u32;
        const saved_rec = _.recursion_depth;
        _.recursion_depth = 0;
        return saved_rec;
    }

    pub fn leaveExpr(*_, saved_rec: u32) {
        _.recursion_depth = saved_rec;
        if (_.expr_depth > 0) _.expr_depth -= 1;
    }

    pub fn enterType(*_): ParseError!u32 {
        const next = (_.type_depth as usize) + 1;
        if (next > _.limits.max_type_depth) {
            if (!_.suppress_errors) {
                emitLimitDiagnostic(_.diags, LimitKind.TypeDepth, next, _.limits.max_type_depth, _.peekSpan()) catch return ParseError.OutOfMemory;
            }
            return ParseError.LimitExceeded;
        }
        _.type_depth = next as u32;
        const saved_rec = _.recursion_depth;
        _.recursion_depth = 0;
        return saved_rec;
    }

    pub fn leaveType(*_, saved_rec: u32) {
        _.recursion_depth = saved_rec;
        if (_.type_depth > 0) _.type_depth -= 1;
    }

    pub fn enterStmt(*_): ParseError!u32 {
        const next = (_.stmt_depth as usize) + 1;
        if (next > _.limits.max_stmt_depth) {
            if (!_.suppress_errors) {
                emitLimitDiagnostic(_.diags, LimitKind.StmtDepth, next, _.limits.max_stmt_depth, _.peekSpan()) catch return ParseError.OutOfMemory;
            }
            return ParseError.LimitExceeded;
        }
        _.stmt_depth = next as u32;
        const saved_rec = _.recursion_depth;
        _.recursion_depth = 0;
        return saved_rec;
    }

    pub fn leaveStmt(*_, saved_rec: u32) {
        _.recursion_depth = saved_rec;
        if (_.stmt_depth > 0) _.stmt_depth -= 1;
    }

    pub fn enterRec(*_): ParseError!void {
        _.recursion_depth += 1;
        if ((_.recursion_depth as usize) > _.limits.max_expr_depth) {
            if (!_.suppress_errors) {
                emitLimitDiagnostic(_.diags, LimitKind.ExprDepth, _.recursion_depth as usize, _.limits.max_expr_depth, _.peekSpan()) catch return ParseError.OutOfMemory;
            }
            return ParseError.LimitExceeded;
        }
    }

    pub fn leaveRec(*_) {
        if (_.recursion_depth > 0) _.recursion_depth -= 1;
    }

    // --- AI-First Diagnostic Helpers (1:1 parity with cpc/src/parser/mod.rs) ---

    pub fn pushDiag(
        *_,
        code: []const u8,
        msg: []const u8,
        span: Span?,
        cause: ([]const u8)?,
        help: ([]const u8)?,
        suggestion: ([]const u8)?,
    ): ParseError!void {
        if (_.suppress_errors) return;
        if (_.diags.count() >= _.limits.max_diagnostics) return;
        // Dedup consecutive identical (span, code)
        if (_.diags.items.len > 0) {
            const last = _.diags.items.items[_.diags.items.len - 1];
            const last_code = last.codeText(_.diags.pool.asSlice());
            const same_span = if (s := span) (last.has_span and last.span.start == s.start and last.span.end == s.end) else (!last.has_span);
            if (same_span and std.mem.eql(u8, last_code, code)) {
                return;
            }
        }
        const idx = _.diags.add(code, msg) catch return ParseError.OutOfMemory;
        if (s := span) {
            _.diags.setSpan(idx, s);
        }
        if (c := cause) {
            _.diags.setCause(idx, c) catch return ParseError.OutOfMemory;
        }
        if (h := help) {
            _.diags.setHelp(idx, h) catch return ParseError.OutOfMemory;
        }
        if (sg := suggestion) {
            _.diags.setSuggestion(idx, sg) catch return ParseError.OutOfMemory;
        }
    }

    pub fn emitEndOfInput(*_): ParseError!void {
        _.pushDiag(
            "E0199",
            "end of input reached unexpectedly",
            _.peekSpan(),
            "source code terminated prematurely, likely missing a closing bracket or delimiter.",
            "check for unclosed braces '{', parentheses '(', or quotes.",
            null,
        )?;
    }

    pub fn emitUnexpected(*_, found: TokenKind, span: Span): ParseError!void {
        if (_.suppress_errors) return;
        if (found == TokenKind.Interface) {
            _.pushDiag(
                "E0102",
                "CP does not support 'interface' keyword",
                span,
                "'interface' has been abolished in CP to decouple data layout from behavior.",
                "in CP, use 'trait' for behavior contracts and 'class' / 'struct' for data containers.",
                "replace 'interface' with 'trait': trait <Name> { ... }",
            )?;
            return;
        }
        if (found == TokenKind.Try) {
            _.pushDiag(
                "E0103",
                "traditional try/catch exception block is not supported in CP",
                span,
                "CP has completely abolished try/catch in favor of zero-cost error unions and '?' operator.",
                "use '?' to propagate errors upward, or 'expr catch err => { ... }' / '?? fallback' to handle them.",
                "use 'let val = expr ?;' or 'expr catch err => { ... }'",
            )?;
            return;
        }
        if (found == TokenKind.Mut) {
            _.pushDiag(
                "E0104",
                "'mut' keyword is not used in CP",
                span,
                "in CP, variables declared with 'let' are already mutable by default, and 'const' is used for immutable bindings.",
                "CP has abolished 'mut'. Use 'let' directly for mutable variables and mutable local parameters ('let param: Type'), and use '*' for mutable borrows ('*param: Type').",
                "remove 'mut': use 'let ...' instead",
            )?;
            return;
        }
        if (found == TokenKind.Any) {
            _.pushDiag(
                "E0105",
                "'any' type is not supported in CP",
                span,
                "untyped 'any' is prohibited to ensure strict type safety and zero-cost runtime performance.",
                "use a concrete strong type (e.g. i32, string), a generic type parameter '<T>', or '*anyopaque' for C pointers.",
                "replace 'any' with a concrete type or generic '<T>'",
            )?;
            return;
        }
        if (found == TokenKind.Error) {
            _.pushDiag(
                "E0001",
                "invalid lexical token",
                span,
                "lexer encountered an unrecognized character or malformed literal.",
                "check for stray characters or unclosed literals.",
                null,
            )?;
            return;
        }
        if (found == TokenKind.Dec) {
            _.pushDiag(
                "E0131",
                "'dec' is a reserved decimal type keyword in CP",
                span,
                "'dec' is reserved for CP's built-in fixed-point decimal type and cannot be used as a variable or parameter name.",
                "choose a descriptive identifier name such as 'dec_buf', 'decoded', or 'decoder'.",
                "rename 'dec' to 'dec_buf'",
            )?;
            return;
        }
        let msg = OwnedBytes.init(_.alloc);
        msg.appendSlice("unexpected token '") catch return ParseError.OutOfMemory;
        msg.appendSlice(tokenKindName(found)) catch return ParseError.OutOfMemory;
        msg.appendSlice("'") catch return ParseError.OutOfMemory;
        let cause = OwnedBytes.init(_.alloc);
        cause.appendSlice("parser encountered unexpected token '") catch return ParseError.OutOfMemory;
        cause.appendSlice(tokenKindName(found)) catch return ParseError.OutOfMemory;
        cause.appendSlice("'") catch return ParseError.OutOfMemory;
        _.pushDiag(
            "E0100",
            msg.asSlice(),
            span,
            cause.asSlice(),
            "check the syntax around this token.",
            null,
        )?;
    }

    pub fn emitExpected(*_, expected: TokenKind, found: TokenKind, span: Span): ParseError!void {
        if (_.suppress_errors) return;
        if (found == TokenKind.Error) {
            _.pushDiag(
                "E0001",
                "invalid lexical token",
                span,
                "lexer encountered an unrecognized character or malformed literal.",
                "check for stray characters or unclosed literals.",
                null,
            )?;
            return;
        }
        if (found == TokenKind.Dec) {
            _.pushDiag(
                "E0131",
                "'dec' is a reserved decimal type keyword in CP",
                span,
                "'dec' is reserved for CP's built-in fixed-point decimal type and cannot be used as an identifier.",
                "choose a descriptive identifier name such as 'dec_buf', 'decoded', or 'decoder'.",
                "rename 'dec' to 'dec_buf'",
            )?;
            return;
        }
        if (expected == TokenKind.LParen) {
            _.pushDiag(
                "E0101",
                "control flow statement must be enclosed in parentheses",
                span,
                "in CP, control flow statements ('if', 'while', 'for') must be enclosed in parentheses to eliminate ambiguity with struct literal syntax and maintain syntax consistency.",
                "headers in 'if', 'while' and 'for' must be enclosed in parentheses: if (condition) { ... }, while (condition) { ... }, for (item of collection) { ... }",
                "wrap the control flow expression in parentheses",
            )?;
            return;
        }
        let msg = OwnedBytes.init(_.alloc);
        msg.appendSlice("expected token '") catch return ParseError.OutOfMemory;
        msg.appendSlice(tokenKindName(expected)) catch return ParseError.OutOfMemory;
        msg.appendSlice("', found '") catch return ParseError.OutOfMemory;
        msg.appendSlice(tokenKindName(found)) catch return ParseError.OutOfMemory;
        msg.appendSlice("'") catch return ParseError.OutOfMemory;
        _.pushDiag(
            "E0111",
            msg.asSlice(),
            span,
            msg.asSlice(),
            "ensure that the expected delimiter or token is provided.",
            null,
        )?;
    }

    pub fn emitGeneric(*_, msg: []const u8, span: Span): ParseError!void {
        if (_.suppress_errors) return;
        _.pushDiag("E0190", msg, span, msg, "check syntax matching CP language grammar rules.", null)?;
    }

    // --- Identifier Parsing ---

    pub fn isIdentToken(&_, kind: TokenKind): bool {
        return isContextualIdent(kind);
    }

    pub fn parseIdent(*_): ParseError!Ident {
        if (_.isAtEnd()) {
            _.emitEndOfInput()?;
            return ParseError.EndOfInput;
        }
        const tok = _.peek();
        if (isContextualIdent(tok.kind)) {
            const consumed = _.bump()?;
            const sym = _.internToken(consumed)?;
            return Ident.new(consumed.span, sym);
        }
        const bad = _.bump()?;
        _.emitUnexpected(bad.kind, bad.span)?;
        return ParseError.SyntaxError;
    }

    /// Parse identifier in member/field position where even most keywords are legal (e.g., `obj.type`, `obj.error`, `obj.match`, `obj.const`).
    pub fn parseMemberIdent(*_): ParseError!Ident {
        if (_.isAtEnd()) {
            _.emitEndOfInput()?;
            return ParseError.EndOfInput;
        }
        const tok = _.peek();
        const allowed = match (tok.kind) {
            TokenKind.Eof,
            TokenKind.Error,
            TokenKind.LParen,
            TokenKind.RParen,
            TokenKind.LBrace,
            TokenKind.RBrace,
            TokenKind.LBracket,
            TokenKind.RBracket,
            TokenKind.Comma,
            TokenKind.Colon,
            TokenKind.ColonAssign,
            TokenKind.Semicolon,
            TokenKind.Dot,
            TokenKind.DotDot,
            TokenKind.DotDotEq,
            TokenKind.DotDotDot,
            TokenKind.Assign,
            TokenKind.Plus,
            TokenKind.Minus,
            TokenKind.Star,
            TokenKind.Slash,
            TokenKind.Percent,
            TokenKind.Eq,
            TokenKind.NotEq,
            TokenKind.Less,
            TokenKind.Greater,
            TokenKind.LessEq,
            TokenKind.GreaterEq,
            TokenKind.Bang,
            TokenKind.Question,
            TokenKind.Ampersand,
            TokenKind.Pipe,
            TokenKind.Caret,
            TokenKind.Tilde,
            TokenKind.FatArrow,
            TokenKind.Arrow,
            TokenKind.StringLiteral,
            TokenKind.TemplateStringRaw,
            TokenKind.IntLiteral,
            TokenKind.FloatLiteral => false,
            else => true,
        };
        if (allowed) {
            const consumed = _.bump()?;
            const sym = _.internToken(consumed)?;
            return Ident.new(consumed.span, sym);
        }
        const bad = _.bump()?;
        _.emitUnexpected(bad.kind, bad.span)?;
        return ParseError.SyntaxError;
    }

    // --- Raw Brace-Balanced Block Scanner (for `zig { ... }`) ---

    /// Assuming current token is `{`, consumes through matching `}` and returns the raw inner source StrRef.
    pub fn consumeRawBracedBlock(*_): ParseError!StrRef {
        const lbrace = _.expect(TokenKind.LBrace)?;
        const inner_start = lbrace.end;
        let depth: u32 = 1;
        let inner_end: u32 = inner_start;
        while (!_.isAtEnd()) {
            const tok = _.bump()?;
            if (tok.kind == TokenKind.LBrace or tok.kind == TokenKind.HashLBrace) {
                depth += 1;
            } else if (tok.kind == TokenKind.RBrace) {
                depth -= 1;
                if (depth == 0) {
                    inner_end = tok.span.start;
                    break;
                }
            }
        }
        if (depth != 0) {
            _.emitEndOfInput()?;
            return ParseError.EndOfInput;
        }
        if (inner_end <= inner_start) return StrRef.empty();
        return StrRef.fromSource(inner_start, inner_end - inner_start);
    }

    // --- Error Recovery (1:1 parity with cpc/src/parser/mod.rs) ---

    pub fn recoverStmt(*_) {
        let brace_depth: u32 = 0;
        let iterations: u32 = 0;
        while (!_.isAtEnd()) {
            iterations += 1;
            if (iterations > 1000) {
                _.pos += 1;
                return;
            }
            const k = _.peekKind();
            if (k == TokenKind.LBrace) {
                brace_depth += 1;
                _.pos += 1;
            } else if (k == TokenKind.RBrace) {
                if (brace_depth > 0) {
                    brace_depth -= 1;
                    _.pos += 1;
                    if (brace_depth == 0) return;
                } else {
                    return;
                }
            } else if (k == TokenKind.Semicolon) {
                _.pos += 1;
                if (brace_depth == 0) return;
            } else if (brace_depth == 0 and (
                k == TokenKind.Let or k == TokenKind.Const or k == TokenKind.If or
                k == TokenKind.While or k == TokenKind.For or k == TokenKind.Return or
                k == TokenKind.Switch or k == TokenKind.Break or k == TokenKind.Continue or
                k == TokenKind.Defer or k == TokenKind.ErrDefer or k == TokenKind.Unsafe
            )) {
                return;
            } else {
                _.pos += 1;
            }
        }
    }

    pub fn recoverModuleItem(*_) {
        let brace_depth: u32 = 0;
        let iterations: u32 = 0;
        while (!_.isAtEnd()) {
            iterations += 1;
            if (iterations > 1000) {
                _.pos += 1;
                return;
            }
            const k = _.peekKind();
            if (k == TokenKind.LBrace) {
                brace_depth += 1;
                _.pos += 1;
            } else if (k == TokenKind.RBrace) {
                if (brace_depth > 0) {
                    brace_depth -= 1;
                    _.pos += 1;
                    if (brace_depth == 0) return;
                } else {
                    _.pos += 1;
                    return;
                }
            } else if (k == TokenKind.Semicolon and brace_depth == 0) {
                _.pos += 1;
                return;
            } else if (brace_depth == 0 and (
                k == TokenKind.Export or k == TokenKind.Pub or k == TokenKind.Private or
                k == TokenKind.Import or k == TokenKind.Class or k == TokenKind.Struct or
                k == TokenKind.Union or k == TokenKind.Enum or k == TokenKind.Fn or
                k == TokenKind.Async or k == TokenKind.TypeKw or k == TokenKind.Const or
                k == TokenKind.Let or k == TokenKind.Var or k == TokenKind.Trait or
                k == TokenKind.Impl or k == TokenKind.Interface or k == TokenKind.At
            )) {
                return;
            } else {
                _.pos += 1;
            }
        }
    }
}
