// packages/chumsky/src/grammar_expr.cp — TokenTree (proc_macro), IncrementalStreamParser (tokio),
// and complete reference grammars (JSON & Arithmetic Pratt Evaluator) built on chumsky.
// Ports chumsky@0.14.2 src/proc_macro.rs & src/tokio.rs concepts plus end-to-end combinator grammars.

const std = @import("std");
import { SimpleSpan } from "./span.cp";
import { ParseValue, ParserExtra } from "./extra.cp";
import { Rich } from "./error.cp";
import { Input, SpannedToken } from "./input.cp";
import { RepeatBounds, ContainerKind } from "./container.cp";
import { ParserEngine, Parser, ParseResult } from "./parser_core.cp";
import { just, justByte, choice, oneOf } from "./primitive.cp";
import { mapParseI64, mapParseF64 } from "./combinator_map.cp";
import { Recursive } from "./recursive.cp";
import { Pratt, infix, prefix, postfix, assocLeft, assocRight, prattAddI64, prattSubI64, prattMulI64, prattDivI64, prattPowI64, prattNegI64, prattFactorialI64 } from "./pratt.cp";
import { whitespace, ident, keyword, int, quotedString } from "./text.cp";
import { signedInt, floatLiteral } from "./number.cp";

// ============================================================================
// 1. TokenTree / Delimiter (ports chumsky::proc_macro TokenStream / Group)
// ============================================================================

/// Delimiter kind for a nested `TokenGroup` (mirrors `proc_macro::Delimiter`).
pub enum Delimiter {
    /// `(...)`
    Parenthesis,
    /// `{...}`
    Brace,
    /// `[...]`
    Bracket,
    /// Invisible / ungrouped
    None,

    fn openByte(): u8? {
        return switch (_) {
            .Parenthesis => '(',
            .Brace => '{',
            .Bracket => '[',
            .None => null,
        };
    }

    fn closeByte(): u8? {
        return switch (_) {
            .Parenthesis => ')',
            .Brace => '}',
            .Bracket => ']',
            .None => null,
        };
    }

    static fn fromOpenByte(b: u8): Delimiter? {
        return switch (b) {
            '(' => .Parenthesis,
            '{' => .Brace,
            '[' => .Bracket,
            else => null,
        };
    }
}

/// Kind of node inside a `TokenTree`.
pub enum TokenTreeKind {
    Group,
    Ident,
    Punct,
    Literal,
}

/// Hierarchical balanced token tree (mirrors `chumsky::proc_macro` nested token stream parsing).
pub struct TokenTree {
    kind: TokenTreeKind = .Ident,
    delimiter: Delimiter = .None,
    text: string = "",
    span: SimpleSpan = SimpleSpan{},
    children: std.ArrayListUnmanaged(TokenTree) = .empty,

    static fn leaf(kind: TokenTreeKind, text: string, span: SimpleSpan): TokenTree {
        return TokenTree{
            kind: kind,
            delimiter: .None,
            text: text,
            span: span,
            children: .empty,
        };
    }

    static fn groupNode(delim: Delimiter, span: SimpleSpan): TokenTree {
        return TokenTree{
            kind: .Group,
            delimiter: delim,
            text: "",
            span: span,
            children: .empty,
        };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.children.items.len) : (i += 1) {
            _.children.items[i].deinit(alloc);
        }
        _.children.deinit(alloc);
    }

    fn childCount(): usize {
        return _.children.items.len;
    }

    fn isGroup(): bool {
        return _.kind == .Group;
    }
}

/// Result of parsing a flat `SpannedToken` stream into a balanced `TokenTree` forest.
pub struct TokenTreeResult {
    trees: std.ArrayListUnmanaged(TokenTree) = .empty,
    errors: std.ArrayListUnmanaged(Rich) = .empty,

    fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.trees.items.len) : (i += 1) {
            _.trees.items[i].deinit(alloc);
        }
        _.trees.deinit(alloc);
        let j: usize = 0;
        while (j < _.errors.items.len) : (j += 1) {
            _.errors.items[j].deinit(alloc);
        }
        _.errors.deinit(alloc);
    }

    fn hasErrors(): bool {
        return _.errors.items.len > 0;
    }

    fn len(): usize {
        return _.trees.items.len;
    }
}

/// Parse a slice of `SpannedToken`s into balanced `TokenTree` groups with error recovery.
pub fn parseTokenTrees(alloc: std.mem.Allocator, tokens: []const SpannedToken): TokenTreeResult! {
    let res = TokenTreeResult{};
    errdefer res.deinit(alloc);
    let idx: usize = 0;
    try parseTreeList(alloc, tokens, *idx, null, *res.trees, *res.errors);
    return res;
}

fn parseTreeList(
    alloc: std.mem.Allocator,
    tokens: []const SpannedToken,
    idx: *usize,
    expected_close: u8?,
    out: *std.ArrayListUnmanaged(TokenTree),
    errors: *std.ArrayListUnmanaged(Rich),
)! {
    while (idx.* < tokens.len) {
        const tok = tokens[idx.*];
        if (tok.text.len == 1) {
            const b = tok.text[0];
            if (exp := expected_close) {
                if (b == exp) {
                    idx.* += 1;
                    return;
                }
            }
            if (delim := Delimiter.fromOpenByte(b)) {
                const start_span = tok.span;
                idx.* += 1;
                let grp = TokenTree.groupNode(delim, start_span);
                errdefer grp.deinit(alloc);
                try parseTreeList(alloc, tokens, idx, delim.closeByte(), *grp.children, errors);
                if (idx.* > 0 && idx.* <= tokens.len) {
                    grp.span = start_span.toEnd(tokens[idx.* - 1].span);
                }
                try out.append(alloc, grp);
                continue;
            }
            if (b == ')' || b == '}' || b == ']') {
                try errors.append(alloc, Rich.custom(tok.span, "unmatched closing delimiter"));
                idx.* += 1;
                continue;
            }
        }
        const kind: TokenTreeKind = switch (tok.tag) {
            1, 6 => .Ident,
            2, 3, 4, 5 => .Literal,
            else => .Punct,
        };
        try out.append(alloc, TokenTree.leaf(kind, tok.text, tok.span));
        idx.* += 1;
    }
    if (expected_close != null) {
        const eoi = if (tokens.len > 0) tokens[tokens.len - 1].span.atEnd() else SimpleSpan{};
        try errors.append(alloc, Rich.custom(eoi, "unclosed delimiter group"));
    }
}

// ============================================================================
// 2. Incremental / Streaming Push Parser (ports chumsky::tokio streaming model)
// ============================================================================

/// Status returned after feeding a chunk into `IncrementalParser`.
pub enum FeedStatus {
    /// More input chunks are needed before parsing can complete.
    NeedMore,
    /// Input was completely parsed (or EOF reached).
    Complete,
    /// Input exceeded the configured maximum buffer limit.
    BufferLimitExceeded,
}

/// Chunked incremental push-parser buffering incoming bytes until EOF or delimiter completion.
pub struct IncrementalParser {
    alloc: std.mem.Allocator,
    buffer: std.ArrayListUnmanaged(u8) = .empty,
    max_buffer_bytes: usize = 1024 * 1024,
    eof: bool = false,
    chunks_received: usize = 0,

    static fn init(alloc: std.mem.Allocator): IncrementalParser {
        return IncrementalParser{
            alloc: alloc,
            buffer: .empty,
            max_buffer_bytes: 1024 * 1024,
            eof: false,
            chunks_received: 0,
        };
    }

    static fn withLimit(alloc: std.mem.Allocator, max_bytes: usize): IncrementalParser {
        return IncrementalParser{
            alloc: alloc,
            buffer: .empty,
            max_buffer_bytes: max_bytes,
            eof: false,
            chunks_received: 0,
        };
    }

    fn deinit(*_) {
        _.buffer.deinit(_.alloc);
    }

    fn feed(*_, chunk: []const u8): FeedStatus! {
        if (_.buffer.items.len + chunk.len > _.max_buffer_bytes) {
            return .BufferLimitExceeded;
        }
        try _.buffer.appendSlice(_.alloc, chunk);
        _.chunks_received += 1;
        return if (_.eof) .Complete else .NeedMore;
    }

    fn finish(*_): FeedStatus {
        _.eof = true;
        return .Complete;
    }

    fn parseWith(*_, parser: Parser): ParseResult! {
        return parser.parse(_.buffer.items);
    }

    fn parseWithExtra(*_, parser: Parser, extra: ParserExtra): ParseResult! {
        return parser.parseWithExtra(_.buffer.items, extra);
    }

    fn reset(*_) {
        _.buffer.clearRetainingCapacity();
        _.eof = false;
        _.chunks_received = 0;
    }

    fn bufferedBytes(): usize {
        return _.buffer.items.len;
    }

    fn chunkCount(): usize {
        return _.chunks_received;
    }
}

// ============================================================================
// 3. Built-in End-to-End Chumsky Grammars (JSON & Pratt Arithmetic Calculator)
// ============================================================================

/// Build a complete RFC 8259 JSON parser using `chumsky` combinators (`Recursive`, `choice`,
/// `separatedBy`, `delimitedBy`, `padded`, `quotedString`, `floatLiteral`).
pub fn buildJsonParser(engine: *ParserEngine): Parser! {
    let value_rec = try Recursive.declare(engine, "json_value");
    const value_ref = value_rec.asParser();

    const ws = try whitespace(engine);
    const raw_null = try just(engine, "null");
    const j_null = try raw_null.to(.Unit);
    const raw_true = try just(engine, "true");
    const j_true = try raw_true.to(.Bool(true));
    const raw_false = try just(engine, "false");
    const j_false = try raw_false.to(.Bool(false));
    const j_num = try floatLiteral(engine);
    const j_str = try quotedString(engine);

    const raw_comma = try justByte(engine, ',');
    const comma = try raw_comma.paddedBy(ws);
    const raw_colon = try justByte(engine, ':');
    const colon = try raw_colon.paddedBy(ws);
    const raw_lbrack = try justByte(engine, '[');
    const lbrack = try raw_lbrack.paddedBy(ws);
    const raw_rbrack = try justByte(engine, ']');
    const rbrack = try raw_rbrack.paddedBy(ws);
    const raw_lbrace = try justByte(engine, '{');
    const lbrace = try raw_lbrace.paddedBy(ws);
    const raw_rbrace = try justByte(engine, '}');
    const rbrace = try raw_rbrace.paddedBy(ws);

    const array_items = try value_ref.separatedBy(comma, RepeatBounds.zeroOrMore(), .List);
    const j_array = try array_items.delimitedBy(lbrack, rbrack);

    const member_key = try j_str.thenIgnore(colon);
    const member = try member_key.then(value_ref);
    const obj_members = try member.separatedBy(comma, RepeatBounds.zeroOrMore(), .Map);
    const j_object = try obj_members.delimitedBy(lbrace, rbrace);

    const branches: [7]Parser = [j_null, j_true, j_false, j_num, j_str, j_array, j_object];
    const body_choice = try choice(engine, branches[0..7]);
    const body = try body_choice.paddedBy(ws);
    value_rec.define(body);
    return value_rec.asParser().labelled("json value");
}

/// Build a full Pratt operator-precedence arithmetic calculator parser supporting:
/// integers, parenthesized sub-expressions, unary `-`, postfix `!` (factorial),
/// right-associative `^` (power), `*`/`/`, and `+`/`-`.
pub fn buildCalcParser(engine: *ParserEngine): Parser! {
    let expr_rec = try Recursive.declare(engine, "expr");
    const expr_ref = expr_rec.asParser();

    const ws = try whitespace(engine);
    const raw_num = try int(engine, 10);
    const num = try raw_num.map(mapParseI64);
    const raw_lp = try justByte(engine, '(');
    const lparen = try raw_lp.paddedBy(ws);
    const raw_rp = try justByte(engine, ')');
    const rparen = try raw_rp.paddedBy(ws);
    const parens = try expr_ref.delimitedBy(lparen, rparen);

    const atom_branches: [2]Parser = [num, parens];
    const atom_choice = try choice(engine, atom_branches[0..2]);
    const atom = try atom_choice.paddedBy(ws);

    const raw_plus = try justByte(engine, '+');
    const op_plus = try raw_plus.paddedBy(ws);
    const raw_minus = try justByte(engine, '-');
    const op_minus = try raw_minus.paddedBy(ws);
    const raw_mul = try justByte(engine, '*');
    const op_mul = try raw_mul.paddedBy(ws);
    const raw_div = try justByte(engine, '/');
    const op_div = try raw_div.paddedBy(ws);
    const raw_pow = try justByte(engine, '^');
    const op_pow = try raw_pow.paddedBy(ws);
    const raw_bang = try justByte(engine, '!');
    const op_bang = try raw_bang.paddedBy(ws);

    let builder = Pratt.init(atom);
    defer builder.deinit(engine.alloc);
    try builder.addInfix(engine.alloc, infix(assocLeft(10), op_plus, prattAddI64));
    try builder.addInfix(engine.alloc, infix(assocLeft(10), op_minus, prattSubI64));
    try builder.addInfix(engine.alloc, infix(assocLeft(20), op_mul, prattMulI64));
    try builder.addInfix(engine.alloc, infix(assocLeft(20), op_div, prattDivI64));
    try builder.addInfix(engine.alloc, infix(assocRight(30), op_pow, prattPowI64));
    try builder.addPrefix(engine.alloc, prefix(40, op_minus, prattNegI64));
    try builder.addPostfix(engine.alloc, postfix(50, op_bang, prattFactorialI64));

    const pratt_p = try builder.build(engine);
    expr_rec.define(pratt_p);
    return expr_rec.asParser().labelled("arithmetic expression");
}
