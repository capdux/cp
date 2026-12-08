// Recursive-descent statement parser + precedence-climbing expression parser for MiniJinja.
// Supports all Jinja2/MiniJinja statements and expressions:
// `if`/`elif`/`else`, `for` (with `if` filter, `recursive`, `else`), `with`, `set` (inline & block),
// `autoescape`, `filter`, `block`, `extends`, `include`, `import`, `from ... import`, `macro`,
// `call`, `do`, `continue`, `break`, ternary `if`/`else`, filters, tests (`is`/`is not`),
// membership (`in`/`not in`), slicing, lists, tuples, maps, and keyword arguments.
// Ported from `minijinja@3.1.0/src/compiler/parser.rs`.

const std = @import("std");
import { bytesEq } from "cap:bin";
import { MjError, ErrorKind, Span, Result } from "../error.cp";
import { SyntaxConfig, WhitespaceConfig } from "../syntax.cp";
import { Value } from "../value/value_core.cp";
import { Token, TokenKind, TokenStream } from "./tokens.cp";
import { tokenize, tokenizeExpression } from "./lexer.cp";
import {
    AstArena,
    ExprId,
    StmtId,
    NO_NODE,
    UnaryOpKind,
    BinOpKind,
    ExprKind,
    ExprNode,
    StmtKind,
    StmtNode,
    CallArg,
    ExprPair,
    NamedExpr,
} from "./ast.cp";

const MAX_PARSER_DEPTH: usize = 150;

/// Recursive-descent parser turning a `TokenStream` into an `AstArena`.
/// Mirrors `minijinja::compiler::parser::Parser`.
pub struct Parser {
    alloc: std.mem.Allocator,
    tokens: []const Token,
    pos: usize = 0,
    depth: usize = 0,
    in_macro: bool = false,
    in_loop: bool = false,
    arena: AstArena = AstArena.init(),

    pub static fn init(alloc: std.mem.Allocator, tokens: []const Token): Parser {
        return Parser{
            alloc: alloc,
            tokens: tokens,
            pos: 0,
            depth: 0,
            in_macro: false,
            in_loop: false,
            arena: AstArena.init(),
        };
    }

    fn current(): Token {
        if (_.pos < _.tokens.len) return _.tokens[_.pos];
        return Token.simple(TokenKind.Eof, Span.zero());
    }

    fn peek(offset: usize): Token {
        const idx = _.pos + offset;
        if (idx < _.tokens.len) return _.tokens[idx];
        return Token.simple(TokenKind.Eof, Span.zero());
    }

    fn advance(*_): Token {
        const tok = _.current();
        if (_.pos < _.tokens.len) _.pos += 1;
        return tok;
    }

    fn check(kind: TokenKind): bool {
        return _.current().kind == kind;
    }

    fn checkIdent(name: []const u8): bool {
        return _.current().isIdent(name);
    }

    fn matchKind(*_, kind: TokenKind): bool {
        if (_.current().kind == kind) {
            _.pos += 1;
            return true;
        }
        return false;
    }

    fn matchIdent(*_, name: []const u8): bool {
        if (_.current().isIdent(name)) {
            _.pos += 1;
            return true;
        }
        return false;
    }

    fn expectKind(*_, kind: TokenKind): Result(Token) {
        const tok = _.current();
        if (tok.kind == kind) {
            _.pos += 1;
            return Result(Token){ .Ok = tok };
        }
        const err = MjError.syntaxErrorOwned(
            _.alloc,
            TokenKind.description(kind),
            tok.span,
        ) catch MjError.syntaxError("unexpected token", tok.span);
        return Result(Token){ .Err = err };
    }

    fn expectIdent(*_): Result(Token) {
        const tok = _.current();
        if (tok.kind == TokenKind.Ident) {
            _.pos += 1;
            return Result(Token){ .Ok = tok };
        }
        return Result(Token){ .Err = MjError.syntaxError("expected identifier", tok.span) };
    }

    fn expectKeyword(*_, kw: []const u8): MjError? {
        const tok = _.current();
        if (tok.isIdent(kw)) {
            _.pos += 1;
            return null;
        }
        const msg = std.fmt.allocPrint(_.alloc, "expected keyword '{s}'", .{kw}) catch {
            return MjError.syntaxError("expected keyword", tok.span);
        };
        defer _.alloc.free(msg);
        return MjError.syntaxErrorOwned(_.alloc, msg, tok.span) catch MjError.syntaxError("expected keyword", tok.span);
    }

    fn enterDepth(*_): MjError? {
        _.depth += 1;
        if (_.depth > MAX_PARSER_DEPTH) {
            return MjError.syntaxError("template nesting depth limit exceeded", _.current().span);
        }
        return null;
    }

    fn leaveDepth(*_) {
        if (_.depth > 0) _.depth -= 1;
    }

    // =========================================================================
    // Top-level entry points
    // =========================================================================

    /// Parses a complete template into `arena.root_stmt` (a `StmtKind.Template` node).
    pub fn parseTemplate(*_): MjError? {
        const start_span = _.current().span;
        let stmts: std.ArrayListUnmanaged(StmtId) = .empty;
        defer stmts.deinit(_.alloc);

        while (!_.check(TokenKind.Eof)) {
            const stmt_res = _.parseStmt();
            if (stmt_res.isErr()) return stmt_res.unwrapErr();
            stmts.append(_.alloc, stmt_res.unwrap()) catch return MjError.new(ErrorKind.InternalError, "out of memory");
        }
        const range = _.arena.addStmtIds(_.alloc, stmts.items) catch return MjError.new(ErrorKind.InternalError, "out of memory");
        const root = _.arena.addStmt(_.alloc, StmtNode{
            kind: StmtKind.Template,
            span: start_span.merge(_.current().span),
            body_start: range[0],
            body_len: range[1],
        }) catch return MjError.new(ErrorKind.InternalError, "out of memory");
        _.arena.root_stmt = root;
        return null;
    }

    /// Parses a standalone expression into `arena.root_expr`.
    pub fn parseStandaloneExpr(*_): MjError? {
        const expr_res = _.parseExpr();
        if (expr_res.isErr()) return expr_res.unwrapErr();
        if (!_.check(TokenKind.Eof)) {
            return MjError.syntaxError("unexpected trailing tokens in expression", _.current().span);
        }
        _.arena.root_expr = expr_res.unwrap();
        return null;
    }

    // =========================================================================
    // Statements
    // =========================================================================

    fn parseBodyUntil(*_, stop_tags: []const []const u8): Result([2]u32) {
        let stmts: std.ArrayListUnmanaged(StmtId) = .empty;
        defer stmts.deinit(_.alloc);

        while (!_.check(TokenKind.Eof)) {
            if (_.check(TokenKind.BlockStart)) {
                const next_tok = _.peek(1);
                if (next_tok.kind == TokenKind.Ident && isStopTag(next_tok.text, stop_tags)) {
                    break;
                }
            }
            const stmt_res = _.parseStmt();
            if (stmt_res.isErr()) return Result([2]u32){ .Err = stmt_res.unwrapErr() };
            stmts.append(_.alloc, stmt_res.unwrap()) catch {
                return Result([2]u32){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
        }
        const range = _.arena.addStmtIds(_.alloc, stmts.items) catch {
            return Result([2]u32){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        return Result([2]u32){ .Ok = range };
    }

    fn parseStmt(*_): Result(StmtId) {
        if (err := _.enterDepth()) return Result(StmtId){ .Err = err };
        defer _.leaveDepth();

        const tok = _.current();
        if (tok.kind == TokenKind.TemplateData) {
            * = _.advance();
            const duped = _.arena.dupeStr(_.alloc, tok.text) catch {
                return Result(StmtId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            const id = _.arena.addStmt(_.alloc, StmtNode{
                kind: StmtKind.EmitRaw,
                span: tok.span,
                name: duped,
            }) catch {
                return Result(StmtId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            return Result(StmtId){ .Ok = id };
        }

        if (tok.kind == TokenKind.VariableStart) {
            * = _.advance();
            const expr_res = _.parseExpr();
            if (expr_res.isErr()) return Result(StmtId){ .Err = expr_res.unwrapErr() };
            const end_res = _.expectKind(TokenKind.VariableEnd);
            if (end_res.isErr()) return Result(StmtId){ .Err = end_res.unwrapErr() };
            const id = _.arena.addStmt(_.alloc, StmtNode{
                kind: StmtKind.EmitExpr,
                span: tok.span.merge(end_res.unwrap().span),
                expr: expr_res.unwrap(),
            }) catch {
                return Result(StmtId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            return Result(StmtId){ .Ok = id };
        }

        if (tok.kind == TokenKind.BlockStart) {
            * = _.advance();
            return _.parseBlockStmt(tok.span);
        }

        return Result(StmtId){ .Err = MjError.syntaxError("unexpected token in template body", tok.span) };
    }

    fn parseBlockStmt(*_, start_span: Span): Result(StmtId) {
        const tag_res = _.expectIdent();
        if (tag_res.isErr()) return Result(StmtId){ .Err = tag_res.unwrapErr() };
        const tag = tag_res.unwrap();

        if (bytesEq(tag.text, "if")) return _.parseIfStmt(start_span);
        if (bytesEq(tag.text, "for")) return _.parseForStmt(start_span);
        if (bytesEq(tag.text, "with")) return _.parseWithStmt(start_span);
        if (bytesEq(tag.text, "set")) return _.parseSetStmt(start_span);
        if (bytesEq(tag.text, "autoescape")) return _.parseAutoEscapeStmt(start_span);
        if (bytesEq(tag.text, "filter")) return _.parseFilterBlockStmt(start_span);
        if (bytesEq(tag.text, "block")) return _.parseBlockDefStmt(start_span);
        if (bytesEq(tag.text, "extends")) return _.parseExtendsStmt(start_span);
        if (bytesEq(tag.text, "include")) return _.parseIncludeStmt(start_span);
        if (bytesEq(tag.text, "import")) return _.parseImportStmt(start_span);
        if (bytesEq(tag.text, "from")) return _.parseFromImportStmt(start_span);
        if (bytesEq(tag.text, "macro")) return _.parseMacroStmt(start_span);
        if (bytesEq(tag.text, "call")) return _.parseCallBlockStmt(start_span);
        if (bytesEq(tag.text, "do")) return _.parseDoStmt(start_span);
        if (bytesEq(tag.text, "continue")) {
            if (!_.in_loop) return Result(StmtId){ .Err = MjError.syntaxError("'continue' outside of loop", tag.span) };
            const end_res = _.expectKind(TokenKind.BlockEnd);
            if (end_res.isErr()) return Result(StmtId){ .Err = end_res.unwrapErr() };
            const id = _.arena.addStmt(_.alloc, StmtNode{ kind: StmtKind.Continue, span: start_span.merge(end_res.unwrap().span) }) catch {
                return Result(StmtId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            return Result(StmtId){ .Ok = id };
        }
        if (bytesEq(tag.text, "break")) {
            if (!_.in_loop) return Result(StmtId){ .Err = MjError.syntaxError("'break' outside of loop", tag.span) };
            const end_res = _.expectKind(TokenKind.BlockEnd);
            if (end_res.isErr()) return Result(StmtId){ .Err = end_res.unwrapErr() };
            const id = _.arena.addStmt(_.alloc, StmtNode{ kind: StmtKind.Break, span: start_span.merge(end_res.unwrap().span) }) catch {
                return Result(StmtId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            return Result(StmtId){ .Ok = id };
        }

        const msg = std.fmt.allocPrint(_.alloc, "unknown statement '{s}'", .{tag.text}) catch {
            return Result(StmtId){ .Err = MjError.syntaxError("unknown statement", tag.span) };
        };
        defer _.alloc.free(msg);
        const err = MjError.syntaxErrorOwned(_.alloc, msg, tag.span) catch MjError.syntaxError("unknown statement", tag.span);
        return Result(StmtId){ .Err = err };
    }

    fn parseIfStmt(*_, start_span: Span): Result(StmtId) {
        const cond_res = _.parseExpr();
        if (cond_res.isErr()) return Result(StmtId){ .Err = cond_res.unwrapErr() };
        const end_hdr = _.expectKind(TokenKind.BlockEnd);
        if (end_hdr.isErr()) return Result(StmtId){ .Err = end_hdr.unwrapErr() };

        const stops: [3][]const u8 = ["elif", "else", "endif"];
        const true_body_res = _.parseBodyUntil(stops[0..3]);
        if (true_body_res.isErr()) return Result(StmtId){ .Err = true_body_res.unwrapErr() };
        const true_range = true_body_res.unwrap();

        let false_start: u32 = 0;
        let false_len: u32 = 0;

        const next_blk = _.expectKind(TokenKind.BlockStart);
        if (next_blk.isErr()) return Result(StmtId){ .Err = MjError.syntaxError("unclosed {% if %} block", start_span) };
        const next_tag_res = _.expectIdent();
        if (next_tag_res.isErr()) return Result(StmtId){ .Err = next_tag_res.unwrapErr() };
        const next_tag = next_tag_res.unwrap();

        if (bytesEq(next_tag.text, "elif")) {
            const elif_res = _.parseIfStmt(next_blk.unwrap().span);
            if (elif_res.isErr()) return elif_res;
            const single: [1]StmtId = [elif_res.unwrap()];
            const r = _.arena.addStmtIds(_.alloc, single[0..1]) catch {
                return Result(StmtId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            false_start = r[0];
            false_len = r[1];
        } else if (bytesEq(next_tag.text, "else")) {
            const else_hdr = _.expectKind(TokenKind.BlockEnd);
            if (else_hdr.isErr()) return Result(StmtId){ .Err = else_hdr.unwrapErr() };
            const endif_stop: [1][]const u8 = ["endif"];
            const false_body_res = _.parseBodyUntil(endif_stop[0..1]);
            if (false_body_res.isErr()) return Result(StmtId){ .Err = false_body_res.unwrapErr() };
            const fr = false_body_res.unwrap();
            false_start = fr[0];
            false_len = fr[1];

            const end_blk = _.expectKind(TokenKind.BlockStart);
            if (end_blk.isErr()) return Result(StmtId){ .Err = MjError.syntaxError("expected {% endif %}", start_span) };
            if (kw_err := _.expectKeyword("endif")) return Result(StmtId){ .Err = kw_err };
            const end_close = _.expectKind(TokenKind.BlockEnd);
            if (end_close.isErr()) return Result(StmtId){ .Err = end_close.unwrapErr() };
        } else if (bytesEq(next_tag.text, "endif")) {
            const end_close = _.expectKind(TokenKind.BlockEnd);
            if (end_close.isErr()) return Result(StmtId){ .Err = end_close.unwrapErr() };
        } else {
            return Result(StmtId){ .Err = MjError.syntaxError("expected elif, else, or endif", next_tag.span) };
        }

        const id = _.arena.addStmt(_.alloc, StmtNode{
            kind: StmtKind.IfCond,
            span: start_span.merge(_.current().span),
            expr: cond_res.unwrap(),
            body_start: true_range[0],
            body_len: true_range[1],
            else_start: false_start,
            else_len: false_len,
        }) catch {
            return Result(StmtId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        return Result(StmtId){ .Ok = id };
    }

    fn parseForStmt(*_, start_span: Span): Result(StmtId) {
        const target_res = _.parseAssignTarget();
        if (target_res.isErr()) return Result(StmtId){ .Err = target_res.unwrapErr() };
        if (kw_err := _.expectKeyword("in")) return Result(StmtId){ .Err = kw_err };
        const iter_res = _.parseExprNoIf();
        if (iter_res.isErr()) return Result(StmtId){ .Err = iter_res.unwrapErr() };

        let filter_expr: ExprId = NO_NODE;
        if (_.matchIdent("if")) {
            const f_res = _.parseExpr();
            if (f_res.isErr()) return Result(StmtId){ .Err = f_res.unwrapErr() };
            filter_expr = f_res.unwrap();
        }
        const recursive = _.matchIdent("recursive");
        const end_hdr = _.expectKind(TokenKind.BlockEnd);
        if (end_hdr.isErr()) return Result(StmtId){ .Err = end_hdr.unwrapErr() };

        const prev_loop = _.in_loop;
        _.in_loop = true;
        const stops: [2][]const u8 = ["else", "endfor"];
        const body_res = _.parseBodyUntil(stops[0..2]);
        _.in_loop = prev_loop;
        if (body_res.isErr()) return Result(StmtId){ .Err = body_res.unwrapErr() };
        const body_range = body_res.unwrap();

        let else_start: u32 = 0;
        let else_len: u32 = 0;

        const next_blk = _.expectKind(TokenKind.BlockStart);
        if (next_blk.isErr()) return Result(StmtId){ .Err = MjError.syntaxError("unclosed {% for %} block", start_span) };
        const next_tag_res = _.expectIdent();
        if (next_tag_res.isErr()) return Result(StmtId){ .Err = next_tag_res.unwrapErr() };
        const next_tag = next_tag_res.unwrap();

        if (bytesEq(next_tag.text, "else")) {
            const else_hdr = _.expectKind(TokenKind.BlockEnd);
            if (else_hdr.isErr()) return Result(StmtId){ .Err = else_hdr.unwrapErr() };
            const endfor_stop: [1][]const u8 = ["endfor"];
            const else_res = _.parseBodyUntil(endfor_stop[0..1]);
            if (else_res.isErr()) return Result(StmtId){ .Err = else_res.unwrapErr() };
            const er = else_res.unwrap();
            else_start = er[0];
            else_len = er[1];

            const end_blk = _.expectKind(TokenKind.BlockStart);
            if (end_blk.isErr()) return Result(StmtId){ .Err = MjError.syntaxError("expected {% endfor %}", start_span) };
            if (kw_err := _.expectKeyword("endfor")) return Result(StmtId){ .Err = kw_err };
            const end_close = _.expectKind(TokenKind.BlockEnd);
            if (end_close.isErr()) return Result(StmtId){ .Err = end_close.unwrapErr() };
        } else if (bytesEq(next_tag.text, "endfor")) {
            const end_close = _.expectKind(TokenKind.BlockEnd);
            if (end_close.isErr()) return Result(StmtId){ .Err = end_close.unwrapErr() };
        } else {
            return Result(StmtId){ .Err = MjError.syntaxError("expected else or endfor", next_tag.span) };
        }

        const id = _.arena.addStmt(_.alloc, StmtNode{
            kind: StmtKind.ForLoop,
            span: start_span.merge(_.current().span),
            target: target_res.unwrap(),
            expr: iter_res.unwrap(),
            filter_expr: filter_expr,
            body_start: body_range[0],
            body_len: body_range[1],
            else_start: else_start,
            else_len: else_len,
            flag_a: recursive,
        }) catch {
            return Result(StmtId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        return Result(StmtId){ .Ok = id };
    }

    fn parseWithStmt(*_, start_span: Span): Result(StmtId) {
        let assigns: std.ArrayListUnmanaged(NamedExpr) = .empty;
        defer assigns.deinit(_.alloc);

        while (!_.check(TokenKind.BlockEnd) && !_.check(TokenKind.Eof)) {
            if (assigns.items.len > 0) {
                const comma = _.expectKind(TokenKind.Comma);
                if (comma.isErr()) return Result(StmtId){ .Err = comma.unwrapErr() };
            }
            const name_res = _.expectIdent();
            if (name_res.isErr()) return Result(StmtId){ .Err = name_res.unwrapErr() };
            const eq_res = _.expectKind(TokenKind.Assign);
            if (eq_res.isErr()) return Result(StmtId){ .Err = eq_res.unwrapErr() };
            const val_res = _.parseExpr();
            if (val_res.isErr()) return Result(StmtId){ .Err = val_res.unwrapErr() };
            const duped = _.arena.dupeStr(_.alloc, name_res.unwrap().text) catch {
                return Result(StmtId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            assigns.append(_.alloc, NamedExpr{ name: duped, expr: val_res.unwrap() }) catch {
                return Result(StmtId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
        }
        const end_hdr = _.expectKind(TokenKind.BlockEnd);
        if (end_hdr.isErr()) return Result(StmtId){ .Err = end_hdr.unwrapErr() };

        const stops: [1][]const u8 = ["endwith"];
        const body_res = _.parseBodyUntil(stops[0..1]);
        if (body_res.isErr()) return Result(StmtId){ .Err = body_res.unwrapErr() };
        const br = body_res.unwrap();

        const end_blk = _.expectKind(TokenKind.BlockStart);
        if (end_blk.isErr()) return Result(StmtId){ .Err = MjError.syntaxError("expected {% endwith %}", start_span) };
        if (kw_err := _.expectKeyword("endwith")) return Result(StmtId){ .Err = kw_err };
        const end_close = _.expectKind(TokenKind.BlockEnd);
        if (end_close.isErr()) return Result(StmtId){ .Err = end_close.unwrapErr() };

        const named_range = _.arena.addNamedExprs(_.alloc, assigns.items) catch {
            return Result(StmtId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        const id = _.arena.addStmt(_.alloc, StmtNode{
            kind: StmtKind.WithBlock,
            span: start_span.merge(end_close.unwrap().span),
            body_start: br[0],
            body_len: br[1],
            named_start: named_range[0],
            named_len: named_range[1],
        }) catch {
            return Result(StmtId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        return Result(StmtId){ .Ok = id };
    }

    fn parseSetStmt(*_, start_span: Span): Result(StmtId) {
        const target_res = _.parseAssignTarget();
        if (target_res.isErr()) return Result(StmtId){ .Err = target_res.unwrapErr() };

        if (_.matchKind(TokenKind.Assign)) {
            const val_res = _.parseExpr();
            if (val_res.isErr()) return Result(StmtId){ .Err = val_res.unwrapErr() };
            const end_tok = _.expectKind(TokenKind.BlockEnd);
            if (end_tok.isErr()) return Result(StmtId){ .Err = end_tok.unwrapErr() };
            const id = _.arena.addStmt(_.alloc, StmtNode{
                kind: StmtKind.Set,
                span: start_span.merge(end_tok.unwrap().span),
                target: target_res.unwrap(),
                expr: val_res.unwrap(),
            }) catch {
                return Result(StmtId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            return Result(StmtId){ .Ok = id };
        }

        // Block set: `{% set x [| filter] %}...{% endset %}`
        let filter_expr: ExprId = NO_NODE;
        if (_.matchKind(TokenKind.Pipe)) {
            const flt_res = _.parseFilterChain(NO_NODE);
            if (flt_res.isErr()) return Result(StmtId){ .Err = flt_res.unwrapErr() };
            filter_expr = flt_res.unwrap();
        }
        const end_hdr = _.expectKind(TokenKind.BlockEnd);
        if (end_hdr.isErr()) return Result(StmtId){ .Err = end_hdr.unwrapErr() };

        const stops: [1][]const u8 = ["endset"];
        const body_res = _.parseBodyUntil(stops[0..1]);
        if (body_res.isErr()) return Result(StmtId){ .Err = body_res.unwrapErr() };
        const br = body_res.unwrap();

        const end_blk = _.expectKind(TokenKind.BlockStart);
        if (end_blk.isErr()) return Result(StmtId){ .Err = MjError.syntaxError("expected {% endset %}", start_span) };
        if (kw_err := _.expectKeyword("endset")) return Result(StmtId){ .Err = kw_err };
        const end_close = _.expectKind(TokenKind.BlockEnd);
        if (end_close.isErr()) return Result(StmtId){ .Err = end_close.unwrapErr() };

        const id = _.arena.addStmt(_.alloc, StmtNode{
            kind: StmtKind.SetBlock,
            span: start_span.merge(end_close.unwrap().span),
            target: target_res.unwrap(),
            filter_expr: filter_expr,
            body_start: br[0],
            body_len: br[1],
        }) catch {
            return Result(StmtId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        return Result(StmtId){ .Ok = id };
    }

    fn parseAutoEscapeStmt(*_, start_span: Span): Result(StmtId) {
        const enabled_res = _.parseExpr();
        if (enabled_res.isErr()) return Result(StmtId){ .Err = enabled_res.unwrapErr() };
        const end_hdr = _.expectKind(TokenKind.BlockEnd);
        if (end_hdr.isErr()) return Result(StmtId){ .Err = end_hdr.unwrapErr() };

        const stops: [1][]const u8 = ["endautoescape"];
        const body_res = _.parseBodyUntil(stops[0..1]);
        if (body_res.isErr()) return Result(StmtId){ .Err = body_res.unwrapErr() };
        const br = body_res.unwrap();

        const end_blk = _.expectKind(TokenKind.BlockStart);
        if (end_blk.isErr()) return Result(StmtId){ .Err = MjError.syntaxError("expected {% endautoescape %}", start_span) };
        if (kw_err := _.expectKeyword("endautoescape")) return Result(StmtId){ .Err = kw_err };
        const end_close = _.expectKind(TokenKind.BlockEnd);
        if (end_close.isErr()) return Result(StmtId){ .Err = end_close.unwrapErr() };

        const id = _.arena.addStmt(_.alloc, StmtNode{
            kind: StmtKind.AutoEscape,
            span: start_span.merge(end_close.unwrap().span),
            expr: enabled_res.unwrap(),
            body_start: br[0],
            body_len: br[1],
        }) catch {
            return Result(StmtId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        return Result(StmtId){ .Ok = id };
    }

    fn parseFilterBlockStmt(*_, start_span: Span): Result(StmtId) {
        const flt_res = _.parseFilterChain(NO_NODE);
        if (flt_res.isErr()) return Result(StmtId){ .Err = flt_res.unwrapErr() };
        const end_hdr = _.expectKind(TokenKind.BlockEnd);
        if (end_hdr.isErr()) return Result(StmtId){ .Err = end_hdr.unwrapErr() };

        const stops: [1][]const u8 = ["endfilter"];
        const body_res = _.parseBodyUntil(stops[0..1]);
        if (body_res.isErr()) return Result(StmtId){ .Err = body_res.unwrapErr() };
        const br = body_res.unwrap();

        const end_blk = _.expectKind(TokenKind.BlockStart);
        if (end_blk.isErr()) return Result(StmtId){ .Err = MjError.syntaxError("expected {% endfilter %}", start_span) };
        if (kw_err := _.expectKeyword("endfilter")) return Result(StmtId){ .Err = kw_err };
        const end_close = _.expectKind(TokenKind.BlockEnd);
        if (end_close.isErr()) return Result(StmtId){ .Err = end_close.unwrapErr() };

        const id = _.arena.addStmt(_.alloc, StmtNode{
            kind: StmtKind.FilterBlock,
            span: start_span.merge(end_close.unwrap().span),
            filter_expr: flt_res.unwrap(),
            body_start: br[0],
            body_len: br[1],
        }) catch {
            return Result(StmtId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        return Result(StmtId){ .Ok = id };
    }

    fn parseBlockDefStmt(*_, start_span: Span): Result(StmtId) {
        const name_res = _.expectIdent();
        if (name_res.isErr()) return Result(StmtId){ .Err = name_res.unwrapErr() };
        const blk_name = _.arena.dupeStr(_.alloc, name_res.unwrap().text) catch {
            return Result(StmtId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        const scoped = _.matchIdent("scoped");
        const required = _.matchIdent("required");
        const end_hdr = _.expectKind(TokenKind.BlockEnd);
        if (end_hdr.isErr()) return Result(StmtId){ .Err = end_hdr.unwrapErr() };

        const stops: [1][]const u8 = ["endblock"];
        const body_res = _.parseBodyUntil(stops[0..1]);
        if (body_res.isErr()) return Result(StmtId){ .Err = body_res.unwrapErr() };
        const br = body_res.unwrap();

        const end_blk = _.expectKind(TokenKind.BlockStart);
        if (end_blk.isErr()) return Result(StmtId){ .Err = MjError.syntaxError("expected {% endblock %}", start_span) };
        if (kw_err := _.expectKeyword("endblock")) return Result(StmtId){ .Err = kw_err };
        // Optional matching block name after `endblock`
        if (_.check(TokenKind.Ident)) {
            const end_name = _.advance();
            if (!bytesEq(end_name.text, blk_name)) {
                return Result(StmtId){ .Err = MjError.syntaxError("mismatched block name in endblock", end_name.span) };
            }
        }
        const end_close = _.expectKind(TokenKind.BlockEnd);
        if (end_close.isErr()) return Result(StmtId){ .Err = end_close.unwrapErr() };

        const id = _.arena.addStmt(_.alloc, StmtNode{
            kind: StmtKind.Block,
            span: start_span.merge(end_close.unwrap().span),
            name: blk_name,
            body_start: br[0],
            body_len: br[1],
            flag_a: required,
            flag_b: scoped,
        }) catch {
            return Result(StmtId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        return Result(StmtId){ .Ok = id };
    }

    fn parseExtendsStmt(*_, start_span: Span): Result(StmtId) {
        const name_res = _.parseExpr();
        if (name_res.isErr()) return Result(StmtId){ .Err = name_res.unwrapErr() };
        const end_tok = _.expectKind(TokenKind.BlockEnd);
        if (end_tok.isErr()) return Result(StmtId){ .Err = end_tok.unwrapErr() };
        const id = _.arena.addStmt(_.alloc, StmtNode{
            kind: StmtKind.Extends,
            span: start_span.merge(end_tok.unwrap().span),
            expr: name_res.unwrap(),
        }) catch {
            return Result(StmtId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        return Result(StmtId){ .Ok = id };
    }

    fn parseIncludeStmt(*_, start_span: Span): Result(StmtId) {
        const name_res = _.parseExpr();
        if (name_res.isErr()) return Result(StmtId){ .Err = name_res.unwrapErr() };
        let ignore_missing = false;
        let with_context = true;
        if (_.matchIdent("ignore")) {
            if (kw_err := _.expectKeyword("missing")) return Result(StmtId){ .Err = kw_err };
            ignore_missing = true;
        }
        if (_.matchIdent("with")) {
            if (kw_err := _.expectKeyword("context")) return Result(StmtId){ .Err = kw_err };
            with_context = true;
        } else if (_.matchIdent("without")) {
            if (kw_err := _.expectKeyword("context")) return Result(StmtId){ .Err = kw_err };
            with_context = false;
        }
        const end_tok = _.expectKind(TokenKind.BlockEnd);
        if (end_tok.isErr()) return Result(StmtId){ .Err = end_tok.unwrapErr() };
        const id = _.arena.addStmt(_.alloc, StmtNode{
            kind: StmtKind.Include,
            span: start_span.merge(end_tok.unwrap().span),
            expr: name_res.unwrap(),
            flag_a: ignore_missing,
            flag_b: with_context,
        }) catch {
            return Result(StmtId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        return Result(StmtId){ .Ok = id };
    }

    fn parseImportStmt(*_, start_span: Span): Result(StmtId) {
        const expr_res = _.parseExpr();
        if (expr_res.isErr()) return Result(StmtId){ .Err = expr_res.unwrapErr() };
        if (kw_err := _.expectKeyword("as")) return Result(StmtId){ .Err = kw_err };
        const alias_res = _.expectIdent();
        if (alias_res.isErr()) return Result(StmtId){ .Err = alias_res.unwrapErr() };
        const alias_name = _.arena.dupeStr(_.alloc, alias_res.unwrap().text) catch {
            return Result(StmtId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        let with_context = false;
        if (_.matchIdent("with")) {
            if (kw_err := _.expectKeyword("context")) return Result(StmtId){ .Err = kw_err };
            with_context = true;
        } else if (_.matchIdent("without")) {
            if (kw_err := _.expectKeyword("context")) return Result(StmtId){ .Err = kw_err };
            with_context = false;
        }
        const end_tok = _.expectKind(TokenKind.BlockEnd);
        if (end_tok.isErr()) return Result(StmtId){ .Err = end_tok.unwrapErr() };
        const id = _.arena.addStmt(_.alloc, StmtNode{
            kind: StmtKind.Import,
            span: start_span.merge(end_tok.unwrap().span),
            name: alias_name,
            expr: expr_res.unwrap(),
            flag_b: with_context,
        }) catch {
            return Result(StmtId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        return Result(StmtId){ .Ok = id };
    }

    fn parseFromImportStmt(*_, start_span: Span): Result(StmtId) {
        const expr_res = _.parseExpr();
        if (expr_res.isErr()) return Result(StmtId){ .Err = expr_res.unwrapErr() };
        if (kw_err := _.expectKeyword("import")) return Result(StmtId){ .Err = kw_err };

        let names: std.ArrayListUnmanaged(NamedExpr) = .empty;
        defer names.deinit(_.alloc);

        while (true) {
            const item_res = _.expectIdent();
            if (item_res.isErr()) return Result(StmtId){ .Err = item_res.unwrapErr() };
            const item_name = _.arena.dupeStr(_.alloc, item_res.unwrap().text) catch {
                return Result(StmtId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            let alias_opt: ([]const u8)? = null;
            if (_.matchIdent("as")) {
                const al_res = _.expectIdent();
                if (al_res.isErr()) return Result(StmtId){ .Err = al_res.unwrapErr() };
                alias_opt = _.arena.dupeStr(_.alloc, al_res.unwrap().text) catch {
                    return Result(StmtId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
            }
            names.append(_.alloc, NamedExpr{ name: item_name, alias: alias_opt, expr: NO_NODE }) catch {
                return Result(StmtId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            if (!_.matchKind(TokenKind.Comma)) break;
        }
        let with_context = false;
        if (_.matchIdent("with")) {
            if (kw_err := _.expectKeyword("context")) return Result(StmtId){ .Err = kw_err };
            with_context = true;
        } else if (_.matchIdent("without")) {
            if (kw_err := _.expectKeyword("context")) return Result(StmtId){ .Err = kw_err };
            with_context = false;
        }
        const end_tok = _.expectKind(TokenKind.BlockEnd);
        if (end_tok.isErr()) return Result(StmtId){ .Err = end_tok.unwrapErr() };

        const named_range = _.arena.addNamedExprs(_.alloc, names.items) catch {
            return Result(StmtId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        const id = _.arena.addStmt(_.alloc, StmtNode{
            kind: StmtKind.FromImport,
            span: start_span.merge(end_tok.unwrap().span),
            expr: expr_res.unwrap(),
            named_start: named_range[0],
            named_len: named_range[1],
            flag_b: with_context,
        }) catch {
            return Result(StmtId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        return Result(StmtId){ .Ok = id };
    }

    fn parseMacroStmt(*_, start_span: Span): Result(StmtId) {
        const name_res = _.expectIdent();
        if (name_res.isErr()) return Result(StmtId){ .Err = name_res.unwrapErr() };
        const macro_name = _.arena.dupeStr(_.alloc, name_res.unwrap().text) catch {
            return Result(StmtId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        const open_p = _.expectKind(TokenKind.ParenOpen);
        if (open_p.isErr()) return Result(StmtId){ .Err = open_p.unwrapErr() };

        let params: std.ArrayListUnmanaged(NamedExpr) = .empty;
        defer params.deinit(_.alloc);

        if (!_.check(TokenKind.ParenClose)) {
            while (true) {
                const p_res = _.expectIdent();
                if (p_res.isErr()) return Result(StmtId){ .Err = p_res.unwrapErr() };
                const p_name = _.arena.dupeStr(_.alloc, p_res.unwrap().text) catch {
                    return Result(StmtId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                let def_expr: ExprId = NO_NODE;
                if (_.matchKind(TokenKind.Assign)) {
                    const d_res = _.parseExpr();
                    if (d_res.isErr()) return Result(StmtId){ .Err = d_res.unwrapErr() };
                    def_expr = d_res.unwrap();
                }
                params.append(_.alloc, NamedExpr{ name: p_name, expr: def_expr }) catch {
                    return Result(StmtId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                if (!_.matchKind(TokenKind.Comma)) break;
                if (_.check(TokenKind.ParenClose)) break;
            }
        }
        const close_p = _.expectKind(TokenKind.ParenClose);
        if (close_p.isErr()) return Result(StmtId){ .Err = close_p.unwrapErr() };
        const end_hdr = _.expectKind(TokenKind.BlockEnd);
        if (end_hdr.isErr()) return Result(StmtId){ .Err = end_hdr.unwrapErr() };

        const prev_macro = _.in_macro;
        _.in_macro = true;
        const stops: [1][]const u8 = ["endmacro"];
        const body_res = _.parseBodyUntil(stops[0..1]);
        _.in_macro = prev_macro;
        if (body_res.isErr()) return Result(StmtId){ .Err = body_res.unwrapErr() };
        const br = body_res.unwrap();

        const end_blk = _.expectKind(TokenKind.BlockStart);
        if (end_blk.isErr()) return Result(StmtId){ .Err = MjError.syntaxError("expected {% endmacro %}", start_span) };
        if (kw_err := _.expectKeyword("endmacro")) return Result(StmtId){ .Err = kw_err };
        const end_close = _.expectKind(TokenKind.BlockEnd);
        if (end_close.isErr()) return Result(StmtId){ .Err = end_close.unwrapErr() };

        const named_range = _.arena.addNamedExprs(_.alloc, params.items) catch {
            return Result(StmtId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        const id = _.arena.addStmt(_.alloc, StmtNode{
            kind: StmtKind.Macro,
            span: start_span.merge(end_close.unwrap().span),
            name: macro_name,
            body_start: br[0],
            body_len: br[1],
            named_start: named_range[0],
            named_len: named_range[1],
        }) catch {
            return Result(StmtId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        return Result(StmtId){ .Ok = id };
    }

    fn parseCallBlockStmt(*_, start_span: Span): Result(StmtId) {
        let caller_params: std.ArrayListUnmanaged(NamedExpr) = .empty;
        defer caller_params.deinit(_.alloc);

        // Optional caller args: `{% call(a, b) macro_call() %}`
        if (_.matchKind(TokenKind.ParenOpen)) {
            if (!_.check(TokenKind.ParenClose)) {
                while (true) {
                    const p_res = _.expectIdent();
                    if (p_res.isErr()) return Result(StmtId){ .Err = p_res.unwrapErr() };
                    const p_name = _.arena.dupeStr(_.alloc, p_res.unwrap().text) catch {
                        return Result(StmtId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    };
                    let def_expr: ExprId = NO_NODE;
                    if (_.matchKind(TokenKind.Assign)) {
                        const d_res = _.parseExpr();
                        if (d_res.isErr()) return Result(StmtId){ .Err = d_res.unwrapErr() };
                        def_expr = d_res.unwrap();
                    }
                    caller_params.append(_.alloc, NamedExpr{ name: p_name, expr: def_expr }) catch {
                        return Result(StmtId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    };
                    if (!_.matchKind(TokenKind.Comma)) break;
                    if (_.check(TokenKind.ParenClose)) break;
                }
            }
            const cp = _.expectKind(TokenKind.ParenClose);
            if (cp.isErr()) return Result(StmtId){ .Err = cp.unwrapErr() };
        }

        const call_res = _.parseExpr();
        if (call_res.isErr()) return Result(StmtId){ .Err = call_res.unwrapErr() };
        const end_hdr = _.expectKind(TokenKind.BlockEnd);
        if (end_hdr.isErr()) return Result(StmtId){ .Err = end_hdr.unwrapErr() };

        const stops: [1][]const u8 = ["endcall"];
        const body_res = _.parseBodyUntil(stops[0..1]);
        if (body_res.isErr()) return Result(StmtId){ .Err = body_res.unwrapErr() };
        const br = body_res.unwrap();

        const end_blk = _.expectKind(TokenKind.BlockStart);
        if (end_blk.isErr()) return Result(StmtId){ .Err = MjError.syntaxError("expected {% endcall %}", start_span) };
        if (kw_err := _.expectKeyword("endcall")) return Result(StmtId){ .Err = kw_err };
        const end_close = _.expectKind(TokenKind.BlockEnd);
        if (end_close.isErr()) return Result(StmtId){ .Err = end_close.unwrapErr() };

        const named_range = _.arena.addNamedExprs(_.alloc, caller_params.items) catch {
            return Result(StmtId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        const id = _.arena.addStmt(_.alloc, StmtNode{
            kind: StmtKind.CallBlock,
            span: start_span.merge(end_close.unwrap().span),
            expr: call_res.unwrap(),
            body_start: br[0],
            body_len: br[1],
            named_start: named_range[0],
            named_len: named_range[1],
        }) catch {
            return Result(StmtId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        return Result(StmtId){ .Ok = id };
    }

    fn parseDoStmt(*_, start_span: Span): Result(StmtId) {
        const expr_res = _.parseExpr();
        if (expr_res.isErr()) return Result(StmtId){ .Err = expr_res.unwrapErr() };
        const end_tok = _.expectKind(TokenKind.BlockEnd);
        if (end_tok.isErr()) return Result(StmtId){ .Err = end_tok.unwrapErr() };
        const id = _.arena.addStmt(_.alloc, StmtNode{
            kind: StmtKind.Do,
            span: start_span.merge(end_tok.unwrap().span),
            expr: expr_res.unwrap(),
        }) catch {
            return Result(StmtId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        return Result(StmtId){ .Ok = id };
    }

    /// Parses an assignment target: `x`, `ns.x`, `a, b`, `(a, b)`.
    fn parseAssignTarget(*_): Result(ExprId) {
        const first_res = _.parseSingleAssignTarget();
        if (first_res.isErr()) return first_res;
        if (!_.check(TokenKind.Comma)) return first_res;

        let items: std.ArrayListUnmanaged(ExprId) = .empty;
        defer items.deinit(_.alloc);
        const start_span = _.arena.getExpr(first_res.unwrap()).span;
        items.append(_.alloc, first_res.unwrap()) catch {
            return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        while (_.matchKind(TokenKind.Comma)) {
            if (_.checkIdent("in") || _.check(TokenKind.Assign) || _.check(TokenKind.ParenClose)) break;
            const next_res = _.parseSingleAssignTarget();
            if (next_res.isErr()) return next_res;
            items.append(_.alloc, next_res.unwrap()) catch {
                return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
        }
        const range = _.arena.addExprIds(_.alloc, items.items) catch {
            return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        const id = _.arena.addExpr(_.alloc, ExprNode{
            kind: ExprKind.List,
            span: start_span.merge(_.current().span),
            items_start: range[0],
            items_len: range[1],
        }) catch {
            return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        return Result(ExprId){ .Ok = id };
    }

    fn parseSingleAssignTarget(*_): Result(ExprId) {
        if (_.matchKind(TokenKind.ParenOpen)) {
            const inner = _.parseAssignTarget();
            if (inner.isErr()) return inner;
            const cp = _.expectKind(TokenKind.ParenClose);
            if (cp.isErr()) return Result(ExprId){ .Err = cp.unwrapErr() };
            return inner;
        }
        const ident_res = _.expectIdent();
        if (ident_res.isErr()) return Result(ExprId){ .Err = ident_res.unwrapErr() };
        const tok = ident_res.unwrap();
        const duped = _.arena.dupeStr(_.alloc, tok.text) catch {
            return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        let node_id = _.arena.addExpr(_.alloc, ExprNode{
            kind: ExprKind.Var,
            span: tok.span,
            name: duped,
        }) catch {
            return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        // Support namespace attribute assignment: `{% set ns.attr = val %}`
        if (_.matchKind(TokenKind.Dot)) {
            const attr_res = _.expectIdent();
            if (attr_res.isErr()) return Result(ExprId){ .Err = attr_res.unwrapErr() };
            const attr_tok = attr_res.unwrap();
            const attr_duped = _.arena.dupeStr(_.alloc, attr_tok.text) catch {
                return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            node_id = _.arena.addExpr(_.alloc, ExprNode{
                kind: ExprKind.GetAttr,
                span: tok.span.merge(attr_tok.span),
                name: attr_duped,
                lhs: node_id,
            }) catch {
                return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
        }
        return Result(ExprId){ .Ok = node_id };
    }

    // =========================================================================
    // Expressions (Jinja2 precedence hierarchy)
    // =========================================================================

    pub fn parseExpr(*_): Result(ExprId) {
        if (err := _.enterDepth()) return Result(ExprId){ .Err = err };
        defer _.leaveDepth();

        const res = _.parseOr();
        if (res.isErr()) return res;
        let expr_id = res.unwrap();

        // Inline conditional: `expr if test_expr [else false_expr]`
        if (_.matchIdent("if")) {
            const cond_res = _.parseOr();
            if (cond_res.isErr()) return cond_res;
            let false_id: ExprId = NO_NODE;
            if (_.matchIdent("else")) {
                const f_res = _.parseExpr();
                if (f_res.isErr()) return f_res;
                false_id = f_res.unwrap();
            }
            const sp = _.arena.getExpr(expr_id).span.merge(_.current().span);
            expr_id = _.arena.addExpr(_.alloc, ExprNode{
                kind: ExprKind.IfExpr,
                span: sp,
                lhs: cond_res.unwrap(),
                rhs: expr_id,
                third: false_id,
            }) catch {
                return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
        }
        return Result(ExprId){ .Ok = expr_id };
    }

    fn parseExprNoIf(*_): Result(ExprId) {
        if (err := _.enterDepth()) return Result(ExprId){ .Err = err };
        defer _.leaveDepth();
        return _.parseOr();
    }

    fn parseOr(*_): Result(ExprId) {
        let left_res = _.parseAnd();
        if (left_res.isErr()) return left_res;
        let left = left_res.unwrap();
        while (_.matchIdent("or")) {
            const right_res = _.parseAnd();
            if (right_res.isErr()) return right_res;
            const right = right_res.unwrap();
            left = _.makeBinOp(BinOpKind.ScOr, left, right) catch {
                return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
        }
        return Result(ExprId){ .Ok = left };
    }

    fn parseAnd(*_): Result(ExprId) {
        let left_res = _.parseNot();
        if (left_res.isErr()) return left_res;
        let left = left_res.unwrap();
        while (_.matchIdent("and")) {
            const right_res = _.parseNot();
            if (right_res.isErr()) return right_res;
            const right = right_res.unwrap();
            left = _.makeBinOp(BinOpKind.ScAnd, left, right) catch {
                return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
        }
        return Result(ExprId){ .Ok = left };
    }

    fn parseNot(*_): Result(ExprId) {
        if (_.checkIdent("not")) {
            const tok = _.advance();
            const inner_res = _.parseNot();
            if (inner_res.isErr()) return inner_res;
            const id = _.arena.addExpr(_.alloc, ExprNode{
                kind: ExprKind.UnaryOp,
                span: tok.span.merge(_.arena.getExpr(inner_res.unwrap()).span),
                unary_op: UnaryOpKind.Not,
                lhs: inner_res.unwrap(),
            }) catch {
                return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            return Result(ExprId){ .Ok = id };
        }
        return _.parseCompare();
    }

    fn parseCompare(*_): Result(ExprId) {
        let left_res = _.parseConcat();
        if (left_res.isErr()) return left_res;
        let left = left_res.unwrap();

        while (true) {
            const op_opt: BinOpKind? = switch (_.current().kind) {
                .Eq => BinOpKind.Eq,
                .Ne => BinOpKind.Ne,
                .Lt => BinOpKind.Lt,
                .Le => BinOpKind.Le,
                .Gt => BinOpKind.Gt,
                .Ge => BinOpKind.Ge,
                else => null,
            };
            if (op := op_opt) {
                * = _.advance();
                const right_res = _.parseConcat();
                if (right_res.isErr()) return right_res;
                left = _.makeBinOp(op, left, right_res.unwrap()) catch {
                    return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                continue;
            }
            if (_.matchIdent("in")) {
                const right_res = _.parseConcat();
                if (right_res.isErr()) return right_res;
                left = _.makeBinOp(BinOpKind.In, left, right_res.unwrap()) catch {
                    return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                continue;
            }
            if (_.checkIdent("not") && _.peek(1).isIdent("in")) {
                const not_tok = _.advance();
                * = _.advance(); // consume `in`
                const right_res = _.parseConcat();
                if (right_res.isErr()) return right_res;
                const in_id = _.makeBinOp(BinOpKind.In, left, right_res.unwrap()) catch {
                    return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                left = _.arena.addExpr(_.alloc, ExprNode{
                    kind: ExprKind.UnaryOp,
                    span: not_tok.span.merge(_.arena.getExpr(in_id).span),
                    unary_op: UnaryOpKind.Not,
                    lhs: in_id,
                }) catch {
                    return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                continue;
            }
            if (_.matchIdent("is")) {
                const negated = _.matchIdent("not");
                const test_res = _.parseTest(left);
                if (test_res.isErr()) return test_res;
                left = test_res.unwrap();
                if (negated) {
                    left = _.arena.addExpr(_.alloc, ExprNode{
                        kind: ExprKind.UnaryOp,
                        span: _.arena.getExpr(left).span,
                        unary_op: UnaryOpKind.Not,
                        lhs: left,
                    }) catch {
                        return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    };
                }
                continue;
            }
            break;
        }
        return Result(ExprId){ .Ok = left };
    }

    fn parseTest(*_, target: ExprId): Result(ExprId) {
        const name_res = _.expectIdent();
        if (name_res.isErr()) return Result(ExprId){ .Err = name_res.unwrapErr() };
        const name_tok = name_res.unwrap();
        const test_name = _.arena.dupeStr(_.alloc, name_tok.text) catch {
            return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };

        let args_start: u32 = 0;
        let args_len: u32 = 0;
        if (_.check(TokenKind.ParenOpen)) {
            const args_res = _.parseCallArgs();
            if (args_res.isErr()) return Result(ExprId){ .Err = args_res.unwrapErr() };
            const ar = args_res.unwrap();
            args_start = ar[0];
            args_len = ar[1];
        } else if (_.canStartTestArg()) {
            // Single unparenthesized argument: e.g. `x is divisibleby 3` or `x is eq 5`
            const arg_res = _.parsePrimary();
            if (arg_res.isErr()) return arg_res;
            const single: [1]CallArg = [CallArg{ expr: arg_res.unwrap() }];
            const ar = _.arena.addCallArgs(_.alloc, single[0..1]) catch {
                return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            args_start = ar[0];
            args_len = ar[1];
        }

        const id = _.arena.addExpr(_.alloc, ExprNode{
            kind: ExprKind.Test,
            span: _.arena.getExpr(target).span.merge(_.current().span),
            name: test_name,
            lhs: target,
            args_start: args_start,
            args_len: args_len,
        }) catch {
            return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        return Result(ExprId){ .Ok = id };
    }

    fn canStartTestArg(): bool {
        const tok = _.current();
        switch (tok.kind) {
            .Str, .Int, .Float, .BracketOpen, .BraceOpen => return true,
            .Ident => {
                if (bytesEq(tok.text, "and") || bytesEq(tok.text, "or") ||
                    bytesEq(tok.text, "else") || bytesEq(tok.text, "if") ||
                    bytesEq(tok.text, "in") || bytesEq(tok.text, "is"))
                {
                    return false;
                }
                return true;
            },
            else => return false,
        }
    }

    fn parseConcat(*_): Result(ExprId) {
        let left_res = _.parseAddSub();
        if (left_res.isErr()) return left_res;
        let left = left_res.unwrap();
        while (_.matchKind(TokenKind.Tilde)) {
            const right_res = _.parseAddSub();
            if (right_res.isErr()) return right_res;
            left = _.makeBinOp(BinOpKind.Concat, left, right_res.unwrap()) catch {
                return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
        }
        return Result(ExprId){ .Ok = left };
    }

    fn parseAddSub(*_): Result(ExprId) {
        let left_res = _.parseMulDiv();
        if (left_res.isErr()) return left_res;
        let left = left_res.unwrap();
        while (true) {
            if (_.matchKind(TokenKind.Plus)) {
                const r = _.parseMulDiv();
                if (r.isErr()) return r;
                left = _.makeBinOp(BinOpKind.Add, left, r.unwrap()) catch {
                    return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
            } else if (_.matchKind(TokenKind.Minus)) {
                const r = _.parseMulDiv();
                if (r.isErr()) return r;
                left = _.makeBinOp(BinOpKind.Sub, left, r.unwrap()) catch {
                    return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
            } else {
                break;
            }
        }
        return Result(ExprId){ .Ok = left };
    }

    fn parseMulDiv(*_): Result(ExprId) {
        let left_res = _.parseUnary();
        if (left_res.isErr()) return left_res;
        let left = left_res.unwrap();
        while (true) {
            if (_.matchKind(TokenKind.Mul)) {
                const r = _.parseUnary();
                if (r.isErr()) return r;
                left = _.makeBinOp(BinOpKind.Mul, left, r.unwrap()) catch {
                    return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
            } else if (_.matchKind(TokenKind.Div)) {
                const r = _.parseUnary();
                if (r.isErr()) return r;
                left = _.makeBinOp(BinOpKind.Div, left, r.unwrap()) catch {
                    return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
            } else if (_.matchKind(TokenKind.FloorDiv)) {
                const r = _.parseUnary();
                if (r.isErr()) return r;
                left = _.makeBinOp(BinOpKind.FloorDiv, left, r.unwrap()) catch {
                    return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
            } else if (_.matchKind(TokenKind.Mod)) {
                const r = _.parseUnary();
                if (r.isErr()) return r;
                left = _.makeBinOp(BinOpKind.Rem, left, r.unwrap()) catch {
                    return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
            } else {
                break;
            }
        }
        return Result(ExprId){ .Ok = left };
    }

    fn parseUnary(*_): Result(ExprId) {
        if (_.check(TokenKind.Minus)) {
            const tok = _.advance();
            const inner = _.parseUnary();
            if (inner.isErr()) return inner;
            const id = _.arena.addExpr(_.alloc, ExprNode{
                kind: ExprKind.UnaryOp,
                span: tok.span.merge(_.arena.getExpr(inner.unwrap()).span),
                unary_op: UnaryOpKind.Neg,
                lhs: inner.unwrap(),
            }) catch {
                return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            return Result(ExprId){ .Ok = id };
        }
        if (_.matchKind(TokenKind.Plus)) {
            return _.parseUnary();
        }
        return _.parsePow();
    }

    fn parsePow(*_): Result(ExprId) {
        let left_res = _.parseFilterExpr();
        if (left_res.isErr()) return left_res;
        let left = left_res.unwrap();
        if (_.matchKind(TokenKind.Pow)) {
            const right_res = _.parseUnary();
            if (right_res.isErr()) return right_res;
            left = _.makeBinOp(BinOpKind.Pow, left, right_res.unwrap()) catch {
                return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
        }
        return Result(ExprId){ .Ok = left };
    }

    fn parseFilterExpr(*_): Result(ExprId) {
        const base_res = _.parsePostfix();
        if (base_res.isErr()) return base_res;
        let expr_id = base_res.unwrap();
        while (_.matchKind(TokenKind.Pipe)) {
            const flt_res = _.parseSingleFilter(expr_id);
            if (flt_res.isErr()) return flt_res;
            expr_id = flt_res.unwrap();
        }
        return Result(ExprId){ .Ok = expr_id };
    }

    fn parseFilterChain(*_, initial: ExprId): Result(ExprId) {
        const first_res = _.parseSingleFilter(initial);
        if (first_res.isErr()) return first_res;
        let expr_id = first_res.unwrap();
        while (_.matchKind(TokenKind.Pipe)) {
            const next_res = _.parseSingleFilter(expr_id);
            if (next_res.isErr()) return next_res;
            expr_id = next_res.unwrap();
        }
        return Result(ExprId){ .Ok = expr_id };
    }

    fn parseSingleFilter(*_, input_expr: ExprId): Result(ExprId) {
        const name_res = _.expectIdent();
        if (name_res.isErr()) return Result(ExprId){ .Err = name_res.unwrapErr() };
        const name_tok = name_res.unwrap();
        const flt_name = _.arena.dupeStr(_.alloc, name_tok.text) catch {
            return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        let args_start: u32 = 0;
        let args_len: u32 = 0;
        if (_.check(TokenKind.ParenOpen)) {
            const args_res = _.parseCallArgs();
            if (args_res.isErr()) return Result(ExprId){ .Err = args_res.unwrapErr() };
            const ar = args_res.unwrap();
            args_start = ar[0];
            args_len = ar[1];
        }
        const id = _.arena.addExpr(_.alloc, ExprNode{
            kind: ExprKind.Filter,
            span: name_tok.span.merge(_.current().span),
            name: flt_name,
            lhs: input_expr,
            args_start: args_start,
            args_len: args_len,
        }) catch {
            return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        return Result(ExprId){ .Ok = id };
    }

    fn parsePostfix(*_): Result(ExprId) {
        const prim_res = _.parsePrimary();
        if (prim_res.isErr()) return prim_res;
        let expr_id = prim_res.unwrap();

        while (true) {
            if (_.matchKind(TokenKind.Dot)) {
                const tok = _.current();
                if (tok.kind == TokenKind.Ident) {
                    * = _.advance();
                    const attr_name = _.arena.dupeStr(_.alloc, tok.text) catch {
                        return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    };
                    expr_id = _.arena.addExpr(_.alloc, ExprNode{
                        kind: ExprKind.GetAttr,
                        span: _.arena.getExpr(expr_id).span.merge(tok.span),
                        name: attr_name,
                        lhs: expr_id,
                    }) catch {
                        return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    };
                } else if (tok.kind == TokenKind.Int) {
                    // Tuple/sequence index shortcut: `foo.0`
                    * = _.advance();
                    const idx_expr = _.arena.addExpr(_.alloc, ExprNode{
                        kind: ExprKind.Const,
                        span: tok.span,
                        const_val: Value.fromI64(tok.int_val),
                    }) catch {
                        return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    };
                    expr_id = _.arena.addExpr(_.alloc, ExprNode{
                        kind: ExprKind.GetItem,
                        span: _.arena.getExpr(expr_id).span.merge(tok.span),
                        lhs: expr_id,
                        rhs: idx_expr,
                    }) catch {
                        return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    };
                } else {
                    return Result(ExprId){ .Err = MjError.syntaxError("expected attribute name or integer index after '.'", tok.span) };
                }
            } else if (_.matchKind(TokenKind.BracketOpen)) {
                const sub_res = _.parseSubscriptOrSlice(expr_id);
                if (sub_res.isErr()) return sub_res;
                expr_id = sub_res.unwrap();
            } else if (_.check(TokenKind.ParenOpen)) {
                const args_res = _.parseCallArgs();
                if (args_res.isErr()) return Result(ExprId){ .Err = args_res.unwrapErr() };
                const ar = args_res.unwrap();
                expr_id = _.arena.addExpr(_.alloc, ExprNode{
                    kind: ExprKind.Call,
                    span: _.arena.getExpr(expr_id).span.merge(_.current().span),
                    lhs: expr_id,
                    args_start: ar[0],
                    args_len: ar[1],
                }) catch {
                    return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
            } else {
                break;
            }
        }
        return Result(ExprId){ .Ok = expr_id };
    }

    fn parseSubscriptOrSlice(*_, target: ExprId): Result(ExprId) {
        let start_expr: ExprId = NO_NODE;
        let stop_expr: ExprId = NO_NODE;
        let step_expr: ExprId = NO_NODE;
        let is_slice = false;

        if (!_.check(TokenKind.Colon)) {
            const e_res = _.parseExpr();
            if (e_res.isErr()) return e_res;
            start_expr = e_res.unwrap();
        }
        if (_.matchKind(TokenKind.Colon)) {
            is_slice = true;
            if (!_.check(TokenKind.Colon) && !_.check(TokenKind.BracketClose)) {
                const e_res = _.parseExpr();
                if (e_res.isErr()) return e_res;
                stop_expr = e_res.unwrap();
            }
            if (_.matchKind(TokenKind.Colon)) {
                if (!_.check(TokenKind.BracketClose)) {
                    const e_res = _.parseExpr();
                    if (e_res.isErr()) return e_res;
                    step_expr = e_res.unwrap();
                }
            }
        }
        const close_b = _.expectKind(TokenKind.BracketClose);
        if (close_b.isErr()) return Result(ExprId){ .Err = close_b.unwrapErr() };

        if (is_slice) {
            const id = _.arena.addExpr(_.alloc, ExprNode{
                kind: ExprKind.Slice,
                span: _.arena.getExpr(target).span.merge(close_b.unwrap().span),
                lhs: target,
                rhs: start_expr,
                third: stop_expr,
                fourth: step_expr,
            }) catch {
                return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            return Result(ExprId){ .Ok = id };
        }
        const id = _.arena.addExpr(_.alloc, ExprNode{
            kind: ExprKind.GetItem,
            span: _.arena.getExpr(target).span.merge(close_b.unwrap().span),
            lhs: target,
            rhs: start_expr,
        }) catch {
            return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        return Result(ExprId){ .Ok = id };
    }

    fn parseCallArgs(*_): Result([2]u32) {
        const open_p = _.expectKind(TokenKind.ParenOpen);
        if (open_p.isErr()) return Result([2]u32){ .Err = open_p.unwrapErr() };

        let args: std.ArrayListUnmanaged(CallArg) = .empty;
        defer args.deinit(_.alloc);

        if (!_.check(TokenKind.ParenClose)) {
            while (true) {
                if (_.current().kind == TokenKind.Ident && _.peek(1).kind == TokenKind.Assign) {
                    const k_tok = _.advance();
                    * = _.advance(); // '='
                    const val_res = _.parseExpr();
                    if (val_res.isErr()) return Result([2]u32){ .Err = val_res.unwrapErr() };
                    const duped = _.arena.dupeStr(_.alloc, k_tok.text) catch {
                        return Result([2]u32){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    };
                    args.append(_.alloc, CallArg{
                        kw_name: duped,
                        expr: val_res.unwrap(),
                        is_kwarg: true,
                    }) catch {
                        return Result([2]u32){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    };
                } else {
                    const val_res = _.parseExpr();
                    if (val_res.isErr()) return Result([2]u32){ .Err = val_res.unwrapErr() };
                    args.append(_.alloc, CallArg{
                        kw_name: null,
                        expr: val_res.unwrap(),
                        is_kwarg: false,
                    }) catch {
                        return Result([2]u32){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    };
                }
                if (!_.matchKind(TokenKind.Comma)) break;
                if (_.check(TokenKind.ParenClose)) break;
            }
        }
        const close_p = _.expectKind(TokenKind.ParenClose);
        if (close_p.isErr()) return Result([2]u32){ .Err = close_p.unwrapErr() };

        const range = _.arena.addCallArgs(_.alloc, args.items) catch {
            return Result([2]u32){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        return Result([2]u32){ .Ok = range };
    }

    fn parsePrimary(*_): Result(ExprId) {
        const tok = _.current();
        switch (tok.kind) {
            .Ident => {
                * = _.advance();
                if (bytesEq(tok.text, "true") || bytesEq(tok.text, "True")) {
                    return _.makeConst(Value.fromBool(true), tok.span);
                }
                if (bytesEq(tok.text, "false") || bytesEq(tok.text, "False")) {
                    return _.makeConst(Value.fromBool(false), tok.span);
                }
                if (bytesEq(tok.text, "none") || bytesEq(tok.text, "None")) {
                    return _.makeConst(Value.none(), tok.span);
                }
                const duped = _.arena.dupeStr(_.alloc, tok.text) catch {
                    return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                const id = _.arena.addExpr(_.alloc, ExprNode{
                    kind: ExprKind.Var,
                    span: tok.span,
                    name: duped,
                }) catch {
                    return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                return Result(ExprId){ .Ok = id };
            },
            .Str => {
                * = _.advance();
                const val = Value.fromStrOwned(_.alloc, tok.text) catch {
                    return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                return _.makeConst(val, tok.span);
            },
            .Int => {
                * = _.advance();
                return _.makeConst(Value.fromI64(tok.int_val), tok.span);
            },
            .Float => {
                * = _.advance();
                return _.makeConst(Value.fromF64(tok.float_val), tok.span);
            },
            .ParenOpen => {
                * = _.advance();
                if (_.matchKind(TokenKind.ParenClose)) {
                    // Empty tuple `()`
                    const id = _.arena.addExpr(_.alloc, ExprNode{
                        kind: ExprKind.List,
                        span: tok.span.merge(_.current().span),
                    }) catch {
                        return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    };
                    return Result(ExprId){ .Ok = id };
                }
                const first_res = _.parseExpr();
                if (first_res.isErr()) return first_res;
                if (_.matchKind(TokenKind.Comma)) {
                    // Tuple literal `(a, b, ...)` -> compiled as List
                    let items: std.ArrayListUnmanaged(ExprId) = .empty;
                    defer items.deinit(_.alloc);
                    items.append(_.alloc, first_res.unwrap()) catch {
                        return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    };
                    while (!_.check(TokenKind.ParenClose) && !_.check(TokenKind.Eof)) {
                        const elem = _.parseExpr();
                        if (elem.isErr()) return elem;
                        items.append(_.alloc, elem.unwrap()) catch {
                            return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                        };
                        if (!_.matchKind(TokenKind.Comma)) break;
                    }
                    const cp = _.expectKind(TokenKind.ParenClose);
                    if (cp.isErr()) return Result(ExprId){ .Err = cp.unwrapErr() };
                    const range = _.arena.addExprIds(_.alloc, items.items) catch {
                        return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    };
                    const id = _.arena.addExpr(_.alloc, ExprNode{
                        kind: ExprKind.List,
                        span: tok.span.merge(cp.unwrap().span),
                        items_start: range[0],
                        items_len: range[1],
                    }) catch {
                        return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    };
                    return Result(ExprId){ .Ok = id };
                }
                const cp = _.expectKind(TokenKind.ParenClose);
                if (cp.isErr()) return Result(ExprId){ .Err = cp.unwrapErr() };
                return first_res;
            },
            .BracketOpen => {
                * = _.advance();
                let items: std.ArrayListUnmanaged(ExprId) = .empty;
                defer items.deinit(_.alloc);
                if (!_.check(TokenKind.BracketClose)) {
                    while (true) {
                        const elem = _.parseExpr();
                        if (elem.isErr()) return elem;
                        items.append(_.alloc, elem.unwrap()) catch {
                            return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                        };
                        if (!_.matchKind(TokenKind.Comma)) break;
                        if (_.check(TokenKind.BracketClose)) break;
                    }
                }
                const cb = _.expectKind(TokenKind.BracketClose);
                if (cb.isErr()) return Result(ExprId){ .Err = cb.unwrapErr() };
                const range = _.arena.addExprIds(_.alloc, items.items) catch {
                    return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                const id = _.arena.addExpr(_.alloc, ExprNode{
                    kind: ExprKind.List,
                    span: tok.span.merge(cb.unwrap().span),
                    items_start: range[0],
                    items_len: range[1],
                }) catch {
                    return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                return Result(ExprId){ .Ok = id };
            },
            .BraceOpen => {
                * = _.advance();
                let pairs: std.ArrayListUnmanaged(ExprPair) = .empty;
                defer pairs.deinit(_.alloc);
                if (!_.check(TokenKind.BraceClose)) {
                    while (true) {
                        const k_res = _.parseExpr();
                        if (k_res.isErr()) return k_res;
                        const col = _.expectKind(TokenKind.Colon);
                        if (col.isErr()) return Result(ExprId){ .Err = col.unwrapErr() };
                        const v_res = _.parseExpr();
                        if (v_res.isErr()) return v_res;
                        pairs.append(_.alloc, ExprPair{ key: k_res.unwrap(), val: v_res.unwrap() }) catch {
                            return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                        };
                        if (!_.matchKind(TokenKind.Comma)) break;
                        if (_.check(TokenKind.BraceClose)) break;
                    }
                }
                const cb = _.expectKind(TokenKind.BraceClose);
                if (cb.isErr()) return Result(ExprId){ .Err = cb.unwrapErr() };
                const range = _.arena.addExprPairs(_.alloc, pairs.items) catch {
                    return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                const id = _.arena.addExpr(_.alloc, ExprNode{
                    kind: ExprKind.Map,
                    span: tok.span.merge(cb.unwrap().span),
                    pairs_start: range[0],
                    pairs_len: range[1],
                }) catch {
                    return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                return Result(ExprId){ .Ok = id };
            },
            else => return Result(ExprId){ .Err = MjError.syntaxError("unexpected token in expression", tok.span) },
        }
    }

    fn makeConst(*_, val: Value, sp: Span): Result(ExprId) {
        const id = _.arena.addExpr(_.alloc, ExprNode{
            kind: ExprKind.Const,
            span: sp,
            const_val: val,
        }) catch {
            return Result(ExprId){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        return Result(ExprId){ .Ok = id };
    }

    fn makeBinOp(*_, op: BinOpKind, left: ExprId, right: ExprId): ExprId! {
        const sp = _.arena.getExpr(left).span.merge(_.arena.getExpr(right).span);
        return _.arena.addExpr(_.alloc, ExprNode{
            kind: ExprKind.BinOp,
            span: sp,
            bin_op: op,
            lhs: left,
            rhs: right,
        });
    }
}

fn isStopTag(tag: []const u8, stop_tags: []const []const u8): bool {
    let i: usize = 0;
    while (i < stop_tags.len) : (i += 1) {
        if (bytesEq(tag, stop_tags[i])) return true;
    }
    return false;
}

/// Parses a full template source string into an owned `AstArena`.
pub fn parseTemplateSource(
    alloc: std.mem.Allocator,
    source: []const u8,
    syntax: SyntaxConfig,
    ws_config: WhitespaceConfig,
): Result(AstArena) {
    const tok_res = tokenize(alloc, source, syntax, ws_config);
    if (tok_res.isErr()) return Result(AstArena){ .Err = tok_res.unwrapErr() };
    let stream = tok_res.unwrap();
    defer stream.deinit(alloc);

    let parser = Parser.init(alloc, stream.items());
    if (err := parser.parseTemplate()) {
        parser.arena.deinit(alloc);
        return Result(AstArena){ .Err = err };
    }
    return Result(AstArena){ .Ok = parser.arena };
}

/// Parses a standalone Jinja2 expression string into an owned `AstArena`.
pub fn parseExpressionSource(alloc: std.mem.Allocator, source: []const u8): Result(AstArena) {
    const tok_res = tokenizeExpression(alloc, source);
    if (tok_res.isErr()) return Result(AstArena){ .Err = tok_res.unwrapErr() };
    let stream = tok_res.unwrap();
    defer stream.deinit(alloc);

    let parser = Parser.init(alloc, stream.items());
    if (err := parser.parseStandaloneExpr()) {
        parser.arena.deinit(alloc);
        return Result(AstArena){ .Err = err };
    }
    return Result(AstArena){ .Ok = parser.arena };
}
