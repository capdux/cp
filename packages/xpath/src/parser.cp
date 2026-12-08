// Recursive-descent W3C XPath 1.0 parser building an Arena-allocated AST.

const std = @import("std");
import { XPathError } from "./types.cp";
import { parseXPathNumber } from "./nodeset.cp";
import { Token, TokenKind, Lexer } from "./lexer.cp";
import {
    ExprId,
    NULL_EXPR,
    Axis,
    axisFromName,
    NodeTestKind,
    NodeTest,
    Step,
    BinaryOp,
    ExprKind,
    Expr,
    ExprArena,
} from "./ast.cp";

pub struct Parser {
    alloc: std.mem.Allocator,
    tokens: []const Token,
    pos: usize = 0,
    arena: *ExprArena,

    pub static fn init(alloc: std.mem.Allocator, tokens: []const Token, arena: *ExprArena): Parser {
        return Parser{ .alloc = alloc, .tokens = tokens, .pos = 0, .arena = arena };
    }

    fn cur(): Token {
        if (_.pos >= _.tokens.len) {
            return Token{ .kind = TokenKind.Eof, .text = "", .pos = 0 };
        }
        return _.tokens[_.pos];
    }

    fn advance(*_): Token {
        const tok = _.cur();
        if (_.pos < _.tokens.len) _.pos += 1;
        return tok;
    }

    fn matchKind(*_, k: TokenKind): bool {
        if (_.cur().kind == k) {
            _.pos += 1;
            return true;
        }
        return false;
    }

    fn expect(*_, k: TokenKind): Token ! XPathError {
        const tok = _.cur();
        if (tok.kind != k) return XPathError.UnexpectedToken;
        _.pos += 1;
        return tok;
    }

    pub fn parse(*_): ExprId ! XPathError {
        const root = try _.parseOrExpr();
        if (_.cur().kind != TokenKind.Eof) return XPathError.UnexpectedToken;
        return root;
    }

    fn parseOrExpr(*_): ExprId ! XPathError {
        let lhs = try _.parseAndExpr();
        while (_.matchKind(TokenKind.OpOr)) {
            const rhs = try _.parseAndExpr();
            lhs = try _.arena.add(Expr{ .kind = ExprKind.Binary, .bin_op = BinaryOp.Or, .lhs = lhs, .rhs = rhs });
        }
        return lhs;
    }

    fn parseAndExpr(*_): ExprId ! XPathError {
        let lhs = try _.parseEqualityExpr();
        while (_.matchKind(TokenKind.OpAnd)) {
            const rhs = try _.parseEqualityExpr();
            lhs = try _.arena.add(Expr{ .kind = ExprKind.Binary, .bin_op = BinaryOp.And, .lhs = lhs, .rhs = rhs });
        }
        return lhs;
    }

    fn parseEqualityExpr(*_): ExprId ! XPathError {
        let lhs = try _.parseRelationalExpr();
        while (true) {
            const k = _.cur().kind;
            if (k == TokenKind.Eq or k == TokenKind.Neq) {
                * = _.advance();
                const rhs = try _.parseRelationalExpr();
                const op = if (k == TokenKind.Eq) BinaryOp.Eq else BinaryOp.Neq;
                lhs = try _.arena.add(Expr{ .kind = ExprKind.Binary, .bin_op = op, .lhs = lhs, .rhs = rhs });
            } else {
                break;
            }
        }
        return lhs;
    }

    fn parseRelationalExpr(*_): ExprId ! XPathError {
        let lhs = try _.parseAdditiveExpr();
        while (true) {
            const k = _.cur().kind;
            if (k == TokenKind.Lt or k == TokenKind.Lte or k == TokenKind.Gt or k == TokenKind.Gte) {
                * = _.advance();
                const rhs = try _.parseAdditiveExpr();
                const op = if (k == TokenKind.Lt) BinaryOp.Lt
                    else if (k == TokenKind.Lte) BinaryOp.Lte
                    else if (k == TokenKind.Gt) BinaryOp.Gt
                    else BinaryOp.Gte;
                lhs = try _.arena.add(Expr{ .kind = ExprKind.Binary, .bin_op = op, .lhs = lhs, .rhs = rhs });
            } else {
                break;
            }
        }
        return lhs;
    }

    fn parseAdditiveExpr(*_): ExprId ! XPathError {
        let lhs = try _.parseMultiplicativeExpr();
        while (true) {
            const k = _.cur().kind;
            if (k == TokenKind.Plus or k == TokenKind.Minus) {
                * = _.advance();
                const rhs = try _.parseMultiplicativeExpr();
                const op = if (k == TokenKind.Plus) BinaryOp.Add else BinaryOp.Sub;
                lhs = try _.arena.add(Expr{ .kind = ExprKind.Binary, .bin_op = op, .lhs = lhs, .rhs = rhs });
            } else {
                break;
            }
        }
        return lhs;
    }

    fn parseMultiplicativeExpr(*_): ExprId ! XPathError {
        let lhs = try _.parseUnaryExpr();
        while (true) {
            const k = _.cur().kind;
            if (k == TokenKind.OpMul or k == TokenKind.OpDiv or k == TokenKind.OpMod) {
                * = _.advance();
                const rhs = try _.parseUnaryExpr();
                const op = if (k == TokenKind.OpMul) BinaryOp.Mul
                    else if (k == TokenKind.OpDiv) BinaryOp.Div
                    else BinaryOp.Mod;
                lhs = try _.arena.add(Expr{ .kind = ExprKind.Binary, .bin_op = op, .lhs = lhs, .rhs = rhs });
            } else {
                break;
            }
        }
        return lhs;
    }

    fn parseUnaryExpr(*_): ExprId ! XPathError {
        if (_.matchKind(TokenKind.Minus)) {
            const inner = try _.parseUnaryExpr();
            return _.arena.add(Expr{ .kind = ExprKind.UnaryNeg, .lhs = inner });
        }
        return _.parseUnionExpr();
    }

    fn parseUnionExpr(*_): ExprId ! XPathError {
        let lhs = try _.parsePathExpr();
        while (_.matchKind(TokenKind.Pipe)) {
            const rhs = try _.parsePathExpr();
            lhs = try _.arena.add(Expr{ .kind = ExprKind.Binary, .bin_op = BinaryOp.Union, .lhs = lhs, .rhs = rhs });
        }
        return lhs;
    }

    fn isPrimaryStart(k: TokenKind): bool {
        return k == TokenKind.VarRef or k == TokenKind.LParen or
            k == TokenKind.Literal or k == TokenKind.Number or k == TokenKind.FunctionName;
    }

    fn isStepStart(k: TokenKind): bool {
        return k == TokenKind.Dot or k == TokenKind.DotDot or k == TokenKind.At or
            k == TokenKind.AxisName or k == TokenKind.Star or k == TokenKind.NameTest or k == TokenKind.NodeType;
    }

    fn parsePathExpr(*_): ExprId ! XPathError {
        if (_.isPrimaryStart(_.cur().kind)) {
            const filt = try _.parseFilterExpr();
            const k = _.cur().kind;
            if (k == TokenKind.Slash or k == TokenKind.DoubleSlash) {
                let rel_steps = std.ArrayList(Step).empty;
                errdefer {
                    let s: usize = 0;
                    while (s < rel_steps.items.len) { rel_steps.items[s].deinit(_.alloc); s += 1; }
                    rel_steps.deinit(_.alloc);
                }
                if (k == TokenKind.DoubleSlash) {
                    * = _.advance();
                    rel_steps.append(_.alloc, Step{
                        .axis = Axis.DescendantOrSelf,
                        .test_spec = NodeTest{ .kind = NodeTestKind.AnyNode },
                    }) catch return XPathError.OutOfMemory;
                } else {
                    * = _.advance();
                }
                try _.parseRelativeSteps(&rel_steps);
                const rhs = try _.arena.add(Expr{
                    .kind = ExprKind.LocationPath,
                    .is_absolute = false,
                    .steps = rel_steps,
                });
                return _.arena.add(Expr{ .kind = ExprKind.PathExpr, .lhs = filt, .rhs = rhs });
            }
            return filt;
        }
        return _.parseLocationPath();
    }

    fn parseFilterExpr(*_): ExprId ! XPathError {
        const prim = try _.parsePrimaryExpr();
        if (_.cur().kind != TokenKind.LBracket) return prim;
        let preds = std.ArrayList(ExprId).empty;
        errdefer preds.deinit(_.alloc);
        while (_.matchKind(TokenKind.LBracket)) {
            const pred = try _.parseOrExpr();
            * = try _.expect(TokenKind.RBracket);
            preds.append(_.alloc, pred) catch return XPathError.OutOfMemory;
        }
        return _.arena.add(Expr{ .kind = ExprKind.FilterExpr, .lhs = prim, .args = preds });
    }

    fn parsePrimaryExpr(*_): ExprId ! XPathError {
        const tok = _.cur();
        if (tok.kind == TokenKind.Literal) {
            * = _.advance();
            return _.arena.add(Expr{ .kind = ExprKind.Literal, .text = tok.text });
        }
        if (tok.kind == TokenKind.Number) {
            * = _.advance();
            return _.arena.add(Expr{ .kind = ExprKind.Number, .text = tok.text, .num = parseXPathNumber(tok.text) });
        }
        if (tok.kind == TokenKind.VarRef) {
            * = _.advance();
            const q = splitQNameRef(tok.text);
            return _.arena.add(Expr{ .kind = ExprKind.VarRef, .prefix = q.prefix, .text = q.local });
        }
        if (tok.kind == TokenKind.LParen) {
            * = _.advance();
            const inner = try _.parseOrExpr();
            * = try _.expect(TokenKind.RParen);
            return inner;
        }
        if (tok.kind == TokenKind.FunctionName) {
            * = _.advance();
            * = try _.expect(TokenKind.LParen);
            let args = std.ArrayList(ExprId).empty;
            errdefer args.deinit(_.alloc);
            if (_.cur().kind != TokenKind.RParen) {
                while (true) {
                    const arg = try _.parseOrExpr();
                    args.append(_.alloc, arg) catch return XPathError.OutOfMemory;
                    if (!_.matchKind(TokenKind.Comma)) break;
                }
            }
            * = try _.expect(TokenKind.RParen);
            const q = splitQNameRef(tok.text);
            return _.arena.add(Expr{ .kind = ExprKind.FunctionCall, .prefix = q.prefix, .text = q.local, .args = args });
        }
        return XPathError.UnexpectedToken;
    }

    fn parseLocationPath(*_): ExprId ! XPathError {
        let is_abs = false;
        let steps = std.ArrayList(Step).empty;
        errdefer {
            let s: usize = 0;
            while (s < steps.items.len) { steps.items[s].deinit(_.alloc); s += 1; }
            steps.deinit(_.alloc);
        }

        if (_.matchKind(TokenKind.DoubleSlash)) {
            is_abs = true;
            steps.append(_.alloc, Step{
                .axis = Axis.DescendantOrSelf,
                .test_spec = NodeTest{ .kind = NodeTestKind.AnyNode },
            }) catch return XPathError.OutOfMemory;
            try _.parseRelativeSteps(&steps);
        } else if (_.matchKind(TokenKind.Slash)) {
            is_abs = true;
            if (_.isStepStart(_.cur().kind)) {
                try _.parseRelativeSteps(&steps);
            }
        } else {
            try _.parseRelativeSteps(&steps);
        }

        return _.arena.add(Expr{
            .kind = ExprKind.LocationPath,
            .is_absolute = is_abs,
            .steps = steps,
        });
    }

    fn parseRelativeSteps(*_, steps: *std.ArrayList(Step)): void ! XPathError {
        const first = try _.parseStep();
        steps.append(_.alloc, first) catch return XPathError.OutOfMemory;
        while (true) {
            if (_.matchKind(TokenKind.DoubleSlash)) {
                steps.append(_.alloc, Step{
                    .axis = Axis.DescendantOrSelf,
                    .test_spec = NodeTest{ .kind = NodeTestKind.AnyNode },
                }) catch return XPathError.OutOfMemory;
                const next_step = try _.parseStep();
                steps.append(_.alloc, next_step) catch return XPathError.OutOfMemory;
            } else if (_.matchKind(TokenKind.Slash)) {
                const next_step = try _.parseStep();
                steps.append(_.alloc, next_step) catch return XPathError.OutOfMemory;
            } else {
                break;
            }
        }
    }

    fn parseStep(*_): Step ! XPathError {
        // Abbreviated steps: `.` and `..`
        if (_.matchKind(TokenKind.Dot)) {
            return Step{ .axis = Axis.Self, .test_spec = NodeTest{ .kind = NodeTestKind.AnyNode } };
        }
        if (_.matchKind(TokenKind.DotDot)) {
            return Step{ .axis = Axis.Parent, .test_spec = NodeTest{ .kind = NodeTestKind.AnyNode } };
        }

        let axis = Axis.Child;
        if (_.matchKind(TokenKind.At)) {
            axis = Axis.Attribute;
        } else if (_.cur().kind == TokenKind.AxisName) {
            const atok = _.advance();
            * = try _.expect(TokenKind.DoubleColon);
            axis = axisFromName(atok.text) orelse return XPathError.InvalidAxis;
        }

        const nt = try _.parseNodeTest();
        let preds = std.ArrayList(ExprId).empty;
        errdefer preds.deinit(_.alloc);
        while (_.matchKind(TokenKind.LBracket)) {
            const pred = try _.parseOrExpr();
            * = try _.expect(TokenKind.RBracket);
            preds.append(_.alloc, pred) catch return XPathError.OutOfMemory;
        }

        return Step{ .axis = axis, .test_spec = nt, .predicates = preds };
    }

    fn parseNodeTest(*_): NodeTest ! XPathError {
        const tok = _.cur();
        if (tok.kind == TokenKind.Star) {
            * = _.advance();
            return NodeTest{ .kind = NodeTestKind.Wildcard };
        }
        if (tok.kind == TokenKind.NameTest) {
            * = _.advance();
            if (std.mem.endsWith(u8, tok.text, ":*")) {
                return NodeTest{ .kind = NodeTestKind.PrefixWildcard, .prefix = tok.text[0 .. tok.text.len - 2] };
            }
            const q = splitQNameRef(tok.text);
            return NodeTest{ .kind = NodeTestKind.Name, .prefix = q.prefix, .local_name = q.local };
        }
        if (tok.kind == TokenKind.NodeType) {
            * = _.advance();
            * = try _.expect(TokenKind.LParen);
            if (std.mem.eql(u8, tok.text, "processing-instruction")) {
                let target: []const u8 = "";
                if (_.cur().kind == TokenKind.Literal) {
                    target = _.advance().text;
                }
                * = try _.expect(TokenKind.RParen);
                return NodeTest{ .kind = NodeTestKind.ProcessingInstruction, .pi_target = target };
            }
            * = try _.expect(TokenKind.RParen);
            if (std.mem.eql(u8, tok.text, "node")) return NodeTest{ .kind = NodeTestKind.AnyNode };
            if (std.mem.eql(u8, tok.text, "text")) return NodeTest{ .kind = NodeTestKind.Text };
            if (std.mem.eql(u8, tok.text, "comment")) return NodeTest{ .kind = NodeTestKind.Comment };
            return XPathError.InvalidNodeTest;
        }
        return XPathError.InvalidNodeTest;
    }
}

fn splitQNameRef(qname: []const u8): struct { prefix: []const u8, local: []const u8 } {
    if (colon := std.mem.indexOfScalar(u8, qname, ':')) {
        return .{ .prefix = qname[0..colon], .local = qname[colon + 1 ..] };
    }
    return .{ .prefix = "", .local = qname };
}

/// Tokenizes and parses an XPath 1.0 expression string into a self-contained `ExprArena`.
pub fn parseExpression(alloc: std.mem.Allocator, expr_str: []const u8): ExprArena ! XPathError {
    let arena = try ExprArena.init(alloc, expr_str);
    errdefer arena.deinit();

    const tokens = try Lexer.tokenizeAll(alloc, arena.source_copy);
    defer alloc.free(tokens);

    let p = Parser.init(alloc, tokens, &arena);
    arena.root = try p.parse();
    return arena;
}
