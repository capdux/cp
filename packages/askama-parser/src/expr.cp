// packages/askama-parser/src/expr.cp — Full Rust/Jinja expression AST & precedence-climbing parser (mirrors askama_parser::expr)
const std = @import("std");
import {
    Span,
    ParseError,
    ParseErrorKind,
    skipWhitespace,
    isIdentStart,
    isIdentContinue,
    isAsciiDigit,
    startsWithAt,
} from "./span.cp";
import {
    NumLit,
    StrLit,
    CharLit,
    parseNumLit,
    parseStrLit,
    parseCharLit,
} from "./literal.cp";
import {
    TargetId,
    TargetArena,
    parseTarget,
} from "./target.cp";

/// Handle index into `ExprArena`.
pub const ExprId = usize;

/// Expression AST node kind (mirrors `askama_parser::Expr<'a>`).
pub enum ExprKind {
    BoolLit,
    NumLit,
    StrLit,
    CharLit,
    Var,
    Path,
    Array,
    ArrayRepeat,
    Attr,
    Index,
    Filter,
    Unary,
    BinOp,
    Range,
    Group,
    Tuple,
    Call,
    NamedArgument,
    RustMacro,
    Try,
    As,
    Concat,
    LetCond,
    Struct,
    Wildcard,
}

/// Binary operator kind for `ExprKind.BinOp`.
pub enum BinOpKind {
    Or,
    And,
    Eq,
    Ne,
    Lt,
    Le,
    Gt,
    Ge,
    BitOr,
    BitXor,
    BitAnd,
    Shl,
    Shr,
    Add,
    Sub,
    Mul,
    Div,
    Rem,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Or => "||",
            .And => "&&",
            .Eq => "==",
            .Ne => "!=",
            .Lt => "<",
            .Le => "<=",
            .Gt => ">",
            .Ge => ">=",
            .BitOr => "|",
            .BitXor => "^",
            .BitAnd => "&",
            .Shl => "<<",
            .Shr => ">>",
            .Add => "+",
            .Sub => "-",
            .Mul => "*",
            .Div => "/",
            .Rem => "%",
        };
    }

    pub fn precedence(): u8 {
        return switch (_) {
            .Or => 1,
            .And => 2,
            .Eq, .Ne, .Lt, .Le, .Gt, .Ge => 3,
            .BitOr => 4,
            .BitXor => 5,
            .BitAnd => 6,
            .Shl, .Shr => 7,
            .Add, .Sub => 8,
            .Mul, .Div, .Rem => 9,
        };
    }
}

/// Unary operator kind for `ExprKind.Unary`.
pub enum UnaryOpKind {
    Not,
    Neg,
    Deref,
    Ref,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Not => "!",
            .Neg => "-",
            .Deref => "*",
            .Ref => "&",
        };
    }
}

/// Range operator kind (`..` vs `..=`).
pub enum RangeKind {
    Exclusive,
    Inclusive,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Exclusive => "..",
            .Inclusive => "..=",
        };
    }
}

/// Field initializer in a struct expression (`Point { x: 1, y }`).
pub struct ExprStructField {
    pub name: []const u8,
    pub value: ExprId?,
    pub span: Span,
}

/// Arena-stored expression AST node.
pub struct ExprNode {
    pub kind: ExprKind,
    pub span: Span,
    pub text: []const u8,
    pub boolVal: bool,
    pub binOp: BinOpKind,
    pub unaryOp: UnaryOpKind,
    pub rangeKind: RangeKind,
    pub lhs: ExprId?,
    pub rhs: ExprId?,
    pub targetId: TargetId?,
    pub argsStart: usize,
    pub argsLen: usize,
    pub fieldsStart: usize,
    pub fieldsLen: usize,

    pub static fn init(kind: ExprKind, span: Span): ExprNode {
        return ExprNode {
            kind: kind,
            span: span,
            text: "",
            boolVal: false,
            binOp: .Add,
            unaryOp: .Not,
            rangeKind: .Exclusive,
            lhs: null,
            rhs: null,
            targetId: null,
            argsStart: 0,
            argsLen: 0,
            fieldsStart: 0,
            fieldsLen: 0,
        };
    }
}

/// Arena storing all `ExprNode`s, argument lists, and struct fields.
pub struct ExprArena {
    pub nodes: std.ArrayListUnmanaged(ExprNode),
    pub args: std.ArrayListUnmanaged(ExprId),
    pub fields: std.ArrayListUnmanaged(ExprStructField),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): ExprArena {
        return ExprArena {
            nodes: std.ArrayListUnmanaged(ExprNode).empty,
            args: std.ArrayListUnmanaged(ExprId).empty,
            fields: std.ArrayListUnmanaged(ExprStructField).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.nodes.deinit(_.allocator);
        _.args.deinit(_.allocator);
        _.fields.deinit(_.allocator);
    }

    pub fn pushNode(*_, node: ExprNode): ExprId? {
        const id = _.nodes.items.len;
        _.nodes.append(_.allocator, node) catch return null;
        return id;
    }

    pub fn get(id: ExprId): ExprNode {
        return _.nodes.items[id];
    }

    pub fn argsOf(id: ExprId): []const ExprId {
        const n = _.nodes.items[id];
        return _.args.items[n.argsStart..n.argsStart + n.argsLen];
    }

    pub fn fieldsOf(id: ExprId): []const ExprStructField {
        const n = _.nodes.items[id];
        return _.fields.items[n.fieldsStart..n.fieldsStart + n.fieldsLen];
    }

    pub fn count(): usize {
        return _.nodes.items.len;
    }
}

/// Result of parsing an expression.
pub struct ExprParseResult {
    pub id: ExprId,
    pub nextPos: usize,
    pub err: ParseError?,

    pub static fn ok(id: ExprId, nextPos: usize): ExprParseResult {
        return ExprParseResult { id: id, nextPos: nextPos, err: null };
    }

    pub static fn fail(e: ParseError): ExprParseResult {
        return ExprParseResult { id: 0, nextPos: e.span.start, err: e };
    }

    pub fn isOk(): bool {
        return _.err == null;
    }
}

/// Parse a full Askama expression starting at `startPos` inside `src`.
pub fn parseExpr(
    arena: *ExprArena,
    targets: *TargetArena,
    src: []const u8,
    startPos: usize,
    depth: usize,
): ExprParseResult {
    if (depth > 64) {
        return ExprParseResult.fail(ParseError.atOffset(.MaxRecursionDepth, "expression nesting too deep", src, startPos));
    }
    return parseRangeExpr(arena, targets, src, startPos, depth);
}

/// Parse range expressions (`a..b`, `a..=b`, `..b`, `..=b`, `a..`, `..`).
fn parseRangeExpr(
    arena: *ExprArena,
    targets: *TargetArena,
    src: []const u8,
    startPos: usize,
    depth: usize,
): ExprParseResult {
    let pos = skipWhitespace(src, startPos);

    // Prefix range: `..` or `..=`
    if (startsWithAt(src, pos, "..")) {
        const rangeStart = pos;
        let rk: RangeKind = .Exclusive;
        pos += 2;
        if (pos < src.len and src[pos] == '=') {
            rk = .Inclusive;
            pos += 1;
        }
        const afterOp = skipWhitespace(src, pos);
        let rhsId: ExprId? = null;
        let endPos = pos;
        if (afterOp < src.len and canStartExpr(src, afterOp)) {
            const rhsRes = parseConcatExpr(arena, targets, src, afterOp, depth + 1);
            if (rhsRes.err != null) return rhsRes;
            rhsId = rhsRes.id;
            endPos = rhsRes.nextPos;
        }
        let node = ExprNode.init(.Range, Span.init(rangeStart, endPos));
        node.rangeKind = rk;
        node.lhs = null;
        node.rhs = rhsId;
        const id = arena.pushNode(node) orelse {
            return ExprParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, rangeStart));
        };
        return ExprParseResult.ok(id, endPos);
    }

    const lhsRes = parseConcatExpr(arena, targets, src, pos, depth + 1);
    if (lhsRes.err != null) return lhsRes;

    const afterLhs = skipWhitespace(src, lhsRes.nextPos);
    if (startsWithAt(src, afterLhs, "..")) {
        let rk: RangeKind = .Exclusive;
        let opEnd = afterLhs + 2;
        if (opEnd < src.len and src[opEnd] == '=') {
            rk = .Inclusive;
            opEnd += 1;
        }
        const afterOp = skipWhitespace(src, opEnd);
        let rhsId: ExprId? = null;
        let endPos = opEnd;
        if (afterOp < src.len and canStartExpr(src, afterOp)) {
            const rhsRes = parseConcatExpr(arena, targets, src, afterOp, depth + 1);
            if (rhsRes.err != null) return rhsRes;
            rhsId = rhsRes.id;
            endPos = rhsRes.nextPos;
        }
        let node = ExprNode.init(.Range, Span.init(pos, endPos));
        node.rangeKind = rk;
        node.lhs = lhsRes.id;
        node.rhs = rhsId;
        const id = arena.pushNode(node) orelse {
            return ExprParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, pos));
        };
        return ExprParseResult.ok(id, endPos);
    }

    return lhsRes;
}

/// Parse Jinja string concatenation operator `~` (`a ~ b ~ c`).
fn parseConcatExpr(
    arena: *ExprArena,
    targets: *TargetArena,
    src: []const u8,
    startPos: usize,
    depth: usize,
): ExprParseResult {
    const first = parseBinOpExpr(arena, targets, src, startPos, 1, depth + 1);
    if (first.err != null) return first;

    let pos = skipWhitespace(src, first.nextPos);
    if (!(pos < src.len and src[pos] == '~')) {
        return first;
    }

    let parts = std.ArrayListUnmanaged(ExprId).empty;
    defer parts.deinit(arena.allocator);
    parts.append(arena.allocator, first.id) catch {
        return ExprParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, pos));
    };

    while (pos < src.len and src[pos] == '~') {
        pos = skipWhitespace(src, pos + 1);
        const next = parseBinOpExpr(arena, targets, src, pos, 1, depth + 1);
        if (next.err != null) return next;
        parts.append(arena.allocator, next.id) catch {
            return ExprParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, pos));
        };
        pos = skipWhitespace(src, next.nextPos);
    }

    const argsStart = arena.args.items.len;
    arena.args.appendSlice(arena.allocator, parts.items) catch {
        return ExprParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, startPos));
    };
    let node = ExprNode.init(.Concat, Span.init(startPos, pos));
    node.argsStart = argsStart;
    node.argsLen = parts.items.len;
    const id = arena.pushNode(node) orelse {
        return ExprParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, startPos));
    };
    return ExprParseResult.ok(id, pos);
}

struct BinOpMatch {
    pub op: BinOpKind,
    pub len: usize,
}

fn peekBinOp(src: []const u8, pos: usize): BinOpMatch? {
    if (pos >= src.len) return null;
    if (startsWithAt(src, pos, "||")) return BinOpMatch { op: .Or, len: 2 };
    if (startsWithAt(src, pos, "&&")) return BinOpMatch { op: .And, len: 2 };
    if (startsWithAt(src, pos, "==")) return BinOpMatch { op: .Eq, len: 2 };
    if (startsWithAt(src, pos, "!=")) return BinOpMatch { op: .Ne, len: 2 };
    if (startsWithAt(src, pos, "<=")) return BinOpMatch { op: .Le, len: 2 };
    if (startsWithAt(src, pos, ">=")) return BinOpMatch { op: .Ge, len: 2 };
    if (startsWithAt(src, pos, "<<")) return BinOpMatch { op: .Shl, len: 2 };
    if (startsWithAt(src, pos, ">>")) return BinOpMatch { op: .Shr, len: 2 };

    // Jinja keyword logical operators `or` / `and`
    if (startsWithWord(src, pos, "or")) return BinOpMatch { op: .Or, len: 2 };
    if (startsWithWord(src, pos, "and")) return BinOpMatch { op: .And, len: 3 };

    const c = src[pos];
    if (c == '<') return BinOpMatch { op: .Lt, len: 1 };
    if (c == '>') return BinOpMatch { op: .Gt, len: 1 };
    if (c == '^') return BinOpMatch { op: .BitXor, len: 1 };
    if (c == '&') return BinOpMatch { op: .BitAnd, len: 1 };
    if (c == '+') return BinOpMatch { op: .Add, len: 1 };
    if (c == '-') return BinOpMatch { op: .Sub, len: 1 };
    if (c == '*') return BinOpMatch { op: .Mul, len: 1 };
    if (c == '/') return BinOpMatch { op: .Div, len: 1 };
    if (c == '%') return BinOpMatch { op: .Rem, len: 1 };

    // Single `|` followed by non-identifier is bitwise OR; followed by identifier is Askama filter!
    if (c == '|') {
        const after = skipWhitespace(src, pos + 1);
        if (after < src.len and !isIdentStart(src[after])) {
            return BinOpMatch { op: .BitOr, len: 1 };
        }
    }
    return null;
}

/// Precedence-climbing binary expression parser.
fn parseBinOpExpr(
    arena: *ExprArena,
    targets: *TargetArena,
    src: []const u8,
    startPos: usize,
    minPrec: u8,
    depth: usize,
): ExprParseResult {
    let left = parseFilterExpr(arena, targets, src, startPos, depth + 1);
    if (left.err != null) return left;

    while (true) {
        const pos = skipWhitespace(src, left.nextPos);
        const matched = peekBinOp(src, pos) orelse break;
        const prec = matched.op.precedence();
        if (prec < minPrec) break;

        const rhsStart = skipWhitespace(src, pos + matched.len);
        const right = parseBinOpExpr(arena, targets, src, rhsStart, prec + 1, depth + 1);
        if (right.err != null) return right;

        let node = ExprNode.init(.BinOp, Span.init(startPos, right.nextPos));
        node.binOp = matched.op;
        node.lhs = left.id;
        node.rhs = right.id;
        const id = arena.pushNode(node) orelse {
            return ExprParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, pos));
        };
        left = ExprParseResult.ok(id, right.nextPos);
    }

    return left;
}

/// Parse Askama filter chains: `expr | filter_name | filter2(arg1, arg2)`.
fn parseFilterExpr(
    arena: *ExprArena,
    targets: *TargetArena,
    src: []const u8,
    startPos: usize,
    depth: usize,
): ExprParseResult {
    let cur = parseUnaryExpr(arena, targets, src, startPos, depth + 1);
    if (cur.err != null) return cur;

    while (true) {
        const pos = skipWhitespace(src, cur.nextPos);
        if (pos >= src.len or src[pos] != '|') break;
        if (pos + 1 < src.len and src[pos + 1] == '|') break;

        const nameStart = skipWhitespace(src, pos + 1);
        if (nameStart >= src.len or !isIdentStart(src[nameStart])) break;

        let p = nameStart;
        while (p < src.len and isIdentContinue(src[p])) {
            p += 1;
        }
        // Support path-qualified filter names like `filters::my_filter`
        while (startsWithAt(src, p, "::")) {
            p += 2;
            while (p < src.len and isIdentContinue(src[p])) {
                p += 1;
            }
        }
        const filterName = src[nameStart..p];

        let args = std.ArrayListUnmanaged(ExprId).empty;
        defer args.deinit(arena.allocator);
        args.append(arena.allocator, cur.id) catch {
            return ExprParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, pos));
        };

        let afterName = skipWhitespace(src, p);
        let endPos = p;
        if (afterName < src.len and src[afterName] == '(') {
            const callArgs = parseArgList(arena, targets, src, afterName, depth + 1, &args);
            if (e := callArgs.err) return ExprParseResult.fail(e);
            endPos = callArgs.nextPos;
        }

        const argsStart = arena.args.items.len;
        arena.args.appendSlice(arena.allocator, args.items) catch {
            return ExprParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, pos));
        };
        let node = ExprNode.init(.Filter, Span.init(startPos, endPos));
        node.text = filterName;
        node.argsStart = argsStart;
        node.argsLen = args.items.len;
        const id = arena.pushNode(node) orelse {
            return ExprParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, pos));
        };
        cur = ExprParseResult.ok(id, endPos);
    }

    return cur;
}

/// Parse unary prefix operators (`!`, `not`, `-`, `*`, `&`).
fn parseUnaryExpr(
    arena: *ExprArena,
    targets: *TargetArena,
    src: []const u8,
    startPos: usize,
    depth: usize,
): ExprParseResult {
    const pos = skipWhitespace(src, startPos);
    if (pos >= src.len) {
        return ExprParseResult.fail(ParseError.atOffset(.UnexpectedEof, "expected expression", src, pos));
    }

    if (src[pos] == '!' or startsWithWord(src, pos, "not")) {
        const opLen: usize = if (src[pos] == '!') 1 else 3;
        const inner = parseUnaryExpr(arena, targets, src, pos + opLen, depth + 1);
        if (inner.err != null) return inner;
        let node = ExprNode.init(.Unary, Span.init(pos, inner.nextPos));
        node.unaryOp = .Not;
        node.lhs = inner.id;
        const id = arena.pushNode(node) orelse {
            return ExprParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, pos));
        };
        return ExprParseResult.ok(id, inner.nextPos);
    }

    if (src[pos] == '-' or src[pos] == '*' or src[pos] == '&') {
        const uOp: UnaryOpKind = if (src[pos] == '-') .Neg else if (src[pos] == '*') .Deref else .Ref;
        const inner = parseUnaryExpr(arena, targets, src, pos + 1, depth + 1);
        if (inner.err != null) return inner;
        let node = ExprNode.init(.Unary, Span.init(pos, inner.nextPos));
        node.unaryOp = uOp;
        node.lhs = inner.id;
        const id = arena.pushNode(node) orelse {
            return ExprParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, pos));
        };
        return ExprParseResult.ok(id, inner.nextPos);
    }

    return parsePostfixExpr(arena, targets, src, pos, depth + 1);
}

/// Parse postfix operations: `.attr`, `[index]`, `(args)`, `?`, `as Type`.
fn parsePostfixExpr(
    arena: *ExprArena,
    targets: *TargetArena,
    src: []const u8,
    startPos: usize,
    depth: usize,
): ExprParseResult {
    let cur = parsePrimaryExpr(arena, targets, src, startPos, depth + 1);
    if (cur.err != null) return cur;

    while (true) {
        const pos = skipWhitespace(src, cur.nextPos);
        if (pos >= src.len) break;

        // Postfix `?` try operator
        if (src[pos] == '?') {
            let node = ExprNode.init(.Try, Span.init(startPos, pos + 1));
            node.lhs = cur.id;
            const id = arena.pushNode(node) orelse {
                return ExprParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, pos));
            };
            cur = ExprParseResult.ok(id, pos + 1);
            continue;
        }

        // Field / tuple index / method access `.attr` (but not `..` range)
        if (src[pos] == '.' and !startsWithAt(src, pos, "..")) {
            let p = skipWhitespace(src, pos + 1);
            const attrStart = p;
            if (p < src.len and isAsciiDigit(src[p])) {
                while (p < src.len and isAsciiDigit(src[p])) p += 1;
            } else if (p < src.len and isIdentStart(src[p])) {
                while (p < src.len and isIdentContinue(src[p])) p += 1;
            } else {
                return ExprParseResult.fail(ParseError.atOffset(.InvalidExpression, "expected attribute name after '.'", src, p));
            }
            let node = ExprNode.init(.Attr, Span.init(startPos, p));
            node.lhs = cur.id;
            node.text = src[attrStart..p];
            const id = arena.pushNode(node) orelse {
                return ExprParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, pos));
            };
            cur = ExprParseResult.ok(id, p);
            continue;
        }

        // Index `[expr]`
        if (src[pos] == '[') {
            const idxRes = parseExpr(arena, targets, src, pos + 1, depth + 1);
            if (idxRes.err != null) return idxRes;
            const closePos = skipWhitespace(src, idxRes.nextPos);
            if (closePos >= src.len or src[closePos] != ']') {
                return ExprParseResult.fail(ParseError.atOffset(.InvalidExpression, "expected ']' after index expression", src, closePos));
            }
            let node = ExprNode.init(.Index, Span.init(startPos, closePos + 1));
            node.lhs = cur.id;
            node.rhs = idxRes.id;
            const id = arena.pushNode(node) orelse {
                return ExprParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, pos));
            };
            cur = ExprParseResult.ok(id, closePos + 1);
            continue;
        }

        // Function / method call `(arg1, arg2)`
        if (src[pos] == '(') {
            let args = std.ArrayListUnmanaged(ExprId).empty;
            defer args.deinit(arena.allocator);
            const argRes = parseArgList(arena, targets, src, pos, depth + 1, &args);
            if (e := argRes.err) return ExprParseResult.fail(e);
            const argsStart = arena.args.items.len;
            arena.args.appendSlice(arena.allocator, args.items) catch {
                return ExprParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, pos));
            };
            let node = ExprNode.init(.Call, Span.init(startPos, argRes.nextPos));
            node.lhs = cur.id;
            node.argsStart = argsStart;
            node.argsLen = args.items.len;
            const id = arena.pushNode(node) orelse {
                return ExprParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, pos));
            };
            cur = ExprParseResult.ok(id, argRes.nextPos);
            continue;
        }

        // Type cast `as Type`
        if (startsWithWord(src, pos, "as")) {
            let p = skipWhitespace(src, pos + 2);
            const tyStart = p;
            while (p < src.len and (isIdentContinue(src[p]) or src[p] == ':')) {
                p += 1;
            }
            if (p == tyStart) {
                return ExprParseResult.fail(ParseError.atOffset(.InvalidExpression, "expected type name after 'as'", src, p));
            }
            let node = ExprNode.init(.As, Span.init(startPos, p));
            node.lhs = cur.id;
            node.text = src[tyStart..p];
            const id = arena.pushNode(node) orelse {
                return ExprParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, pos));
            };
            cur = ExprParseResult.ok(id, p);
            continue;
        }

        break;
    }

    return cur;
}

/// Parse primary expressions: literals, identifiers/paths, `let pat = expr`, tuples/groups, arrays, macros.
fn parsePrimaryExpr(
    arena: *ExprArena,
    targets: *TargetArena,
    src: []const u8,
    startPos: usize,
    depth: usize,
): ExprParseResult {
    let pos = skipWhitespace(src, startPos);
    if (pos >= src.len) {
        return ExprParseResult.fail(ParseError.atOffset(.UnexpectedEof, "expected primary expression", src, pos));
    }

    // `let pat = expr` conditional binding (used in `{% if let Some(x) = opt %}`)
    if (startsWithWord(src, pos, "let")) {
        const patRes = parseTarget(targets, src, pos + 3, depth + 1);
        if (e := patRes.err) return ExprParseResult.fail(e);
        const eqPos = skipWhitespace(src, patRes.nextPos);
        if (eqPos >= src.len or src[eqPos] != '=') {
            return ExprParseResult.fail(ParseError.atOffset(.InvalidExpression, "expected '=' in let condition", src, eqPos));
        }
        const valRes = parseExpr(arena, targets, src, eqPos + 1, depth + 1);
        if (valRes.err != null) return valRes;
        let node = ExprNode.init(.LetCond, Span.init(pos, valRes.nextPos));
        node.targetId = patRes.id;
        node.lhs = valRes.id;
        const id = arena.pushNode(node) orelse {
            return ExprParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, pos));
        };
        return ExprParseResult.ok(id, valRes.nextPos);
    }

    // Group `(expr)` or Tuple `(a, b, ...)` or unit `()`
    if (src[pos] == '(') {
        return parseGroupOrTuple(arena, targets, src, pos, depth + 1);
    }

    // Array literal `[a, b, c]` or `[val; count]`
    if (src[pos] == '[') {
        return parseArrayExpr(arena, targets, src, pos, depth + 1);
    }

    // String literal
    if (src[pos] == '"'
        or (pos + 1 < src.len and (src[pos] == 'b' or src[pos] == 'c') and (src[pos + 1] == '"' or src[pos + 1] == 'r'))
        or (src[pos] == 'r' and looksLikeRawString(src, pos)))
    {
        const sr = parseStrLit(src, pos);
        if (e := sr.err) return ExprParseResult.fail(e);
        let node = ExprNode.init(.StrLit, sr.lit.span);
        node.text = sr.lit.content;
        const id = arena.pushNode(node) orelse {
            return ExprParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, pos));
        };
        return ExprParseResult.ok(id, sr.nextPos);
    }

    // Char literal
    if (src[pos] == '\'' or (pos + 1 < src.len and src[pos] == 'b' and src[pos + 1] == '\'')) {
        const cr = parseCharLit(src, pos);
        if (e := cr.err) return ExprParseResult.fail(e);
        let node = ExprNode.init(.CharLit, cr.lit.span);
        node.text = cr.lit.content;
        const id = arena.pushNode(node) orelse {
            return ExprParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, pos));
        };
        return ExprParseResult.ok(id, cr.nextPos);
    }

    // Numeric literal
    if (isAsciiDigit(src[pos])) {
        const nr = parseNumLit(src, pos);
        if (e := nr.err) return ExprParseResult.fail(e);
        let node = ExprNode.init(.NumLit, nr.lit.span);
        node.text = src[pos..nr.nextPos];
        const id = arena.pushNode(node) orelse {
            return ExprParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, pos));
        };
        return ExprParseResult.ok(id, nr.nextPos);
    }

    // Identifier, bool literal, wildcard `_`, path `a::b::c`, or Rust macro `vec![...]`
    if (isIdentStart(src[pos]) or startsWithAt(src, pos, "::")) {
        const identStart = pos;
        let isPath = false;
        if (startsWithAt(src, pos, "::")) {
            isPath = true;
            pos += 2;
        }
        while (pos < src.len and isIdentContinue(src[pos])) {
            pos += 1;
        }
        while (startsWithAt(src, pos, "::")) {
            isPath = true;
            pos += 2;
            while (pos < src.len and isIdentContinue(src[pos])) {
                pos += 1;
            }
        }
        const word = src[identStart..pos];

        if (!isPath and std.mem.eql(u8, word, "_")) {
            const node = ExprNode.init(.Wildcard, Span.init(identStart, pos));
            const id = arena.pushNode(node) orelse {
                return ExprParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, identStart));
            };
            return ExprParseResult.ok(id, pos);
        }

        if (!isPath and (std.mem.eql(u8, word, "true") or std.mem.eql(u8, word, "false"))) {
            let node = ExprNode.init(.BoolLit, Span.init(identStart, pos));
            node.text = word;
            node.boolVal = std.mem.eql(u8, word, "true");
            const id = arena.pushNode(node) orelse {
                return ExprParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, identStart));
            };
            return ExprParseResult.ok(id, pos);
        }

        // Rust macro invocation `name!(...)` or `name![...]`
        if (pos < src.len and src[pos] == '!' and !(pos + 1 < src.len and src[pos + 1] == '=')) {
            const afterBang = skipWhitespace(src, pos + 1);
            if (afterBang < src.len and (src[afterBang] == '(' or src[afterBang] == '[' or src[afterBang] == '{')) {
                const closeDelim: u8 = if (src[afterBang] == '(') ')' else if (src[afterBang] == '[') ']' else '}';
                const openDelim = src[afterBang];
                let scan = afterBang + 1;
                let nest: usize = 1;
                while (scan < src.len and nest > 0) {
                    if (src[scan] == openDelim) nest += 1;
                    if (src[scan] == closeDelim) nest -= 1;
                    scan += 1;
                }
                if (nest != 0) {
                    return ExprParseResult.fail(ParseError.atOffset(.InvalidExpression, "unterminated macro arguments", src, afterBang));
                }
                let node = ExprNode.init(.RustMacro, Span.init(identStart, scan));
                node.text = word;
                const id = arena.pushNode(node) orelse {
                    return ExprParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, identStart));
                };
                return ExprParseResult.ok(id, scan);
            }
        }

        let node = ExprNode.init(if (isPath) .Path else .Var, Span.init(identStart, pos));
        node.text = word;
        const id = arena.pushNode(node) orelse {
            return ExprParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, identStart));
        };
        return ExprParseResult.ok(id, pos);
    }

    return ExprParseResult.fail(ParseError.atOffset(.InvalidExpression, "unexpected token in expression", src, pos));
}

struct ArgListResult {
    pub nextPos: usize,
    pub err: ParseError?,
}

fn parseArgList(
    arena: *ExprArena,
    targets: *TargetArena,
    src: []const u8,
    openPos: usize,
    depth: usize,
    outArgs: *std.ArrayListUnmanaged(ExprId),
): ArgListResult {
    let pos = skipWhitespace(src, openPos + 1);
    while (pos < src.len and src[pos] != ')') {
        const argRes = parseExpr(arena, targets, src, pos, depth + 1);
        if (e := argRes.err) return ArgListResult { nextPos: pos, err: e };
        outArgs.append(arena.allocator, argRes.id) catch {
            return ArgListResult {
                nextPos: pos,
                err: ParseError.atOffset(.OutOfMemory, "out of memory", src, pos),
            };
        };
        pos = skipWhitespace(src, argRes.nextPos);
        if (pos < src.len and src[pos] == ',') {
            pos = skipWhitespace(src, pos + 1);
        } else {
            break;
        }
    }
    if (pos >= src.len or src[pos] != ')') {
        return ArgListResult {
            nextPos: pos,
            err: ParseError.atOffset(.InvalidExpression, "expected ')' to close argument list", src, pos),
        };
    }
    return ArgListResult { nextPos: pos + 1, err: null };
}

fn parseGroupOrTuple(
    arena: *ExprArena,
    targets: *TargetArena,
    src: []const u8,
    openPos: usize,
    depth: usize,
): ExprParseResult {
    let pos = skipWhitespace(src, openPos + 1);
    if (pos < src.len and src[pos] == ')') {
        const node = ExprNode.init(.Tuple, Span.init(openPos, pos + 1));
        const id = arena.pushNode(node) orelse {
            return ExprParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, openPos));
        };
        return ExprParseResult.ok(id, pos + 1);
    }

    const first = parseExpr(arena, targets, src, pos, depth + 1);
    if (first.err != null) return first;
    pos = skipWhitespace(src, first.nextPos);

    if (pos < src.len and src[pos] == ')') {
        let node = ExprNode.init(.Group, Span.init(openPos, pos + 1));
        node.lhs = first.id;
        const id = arena.pushNode(node) orelse {
            return ExprParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, openPos));
        };
        return ExprParseResult.ok(id, pos + 1);
    }

    let elems = std.ArrayListUnmanaged(ExprId).empty;
    defer elems.deinit(arena.allocator);
    elems.append(arena.allocator, first.id) catch {
        return ExprParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, openPos));
    };

    while (pos < src.len and src[pos] == ',') {
        pos = skipWhitespace(src, pos + 1);
        if (pos < src.len and src[pos] == ')') break;
        const next = parseExpr(arena, targets, src, pos, depth + 1);
        if (next.err != null) return next;
        elems.append(arena.allocator, next.id) catch {
            return ExprParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, pos));
        };
        pos = skipWhitespace(src, next.nextPos);
    }

    if (pos >= src.len or src[pos] != ')') {
        return ExprParseResult.fail(ParseError.atOffset(.InvalidExpression, "expected ')' to close tuple", src, pos));
    }
    pos += 1;

    const aStart = arena.args.items.len;
    arena.args.appendSlice(arena.allocator, elems.items) catch {
        return ExprParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, openPos));
    };
    let node = ExprNode.init(.Tuple, Span.init(openPos, pos));
    node.argsStart = aStart;
    node.argsLen = elems.items.len;
    const id = arena.pushNode(node) orelse {
        return ExprParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, openPos));
    };
    return ExprParseResult.ok(id, pos);
}

fn parseArrayExpr(
    arena: *ExprArena,
    targets: *TargetArena,
    src: []const u8,
    openPos: usize,
    depth: usize,
): ExprParseResult {
    let pos = skipWhitespace(src, openPos + 1);
    let elems = std.ArrayListUnmanaged(ExprId).empty;
    defer elems.deinit(arena.allocator);

    if (pos < src.len and src[pos] != ']') {
        const first = parseExpr(arena, targets, src, pos, depth + 1);
        if (first.err != null) return first;
        pos = skipWhitespace(src, first.nextPos);

        // Repeat array `[val; count]`
        if (pos < src.len and src[pos] == ';') {
            const cntRes = parseExpr(arena, targets, src, pos + 1, depth + 1);
            if (cntRes.err != null) return cntRes;
            const closePos = skipWhitespace(src, cntRes.nextPos);
            if (closePos >= src.len or src[closePos] != ']') {
                return ExprParseResult.fail(ParseError.atOffset(.InvalidExpression, "expected ']' to close repeat array", src, closePos));
            }
            let node = ExprNode.init(.ArrayRepeat, Span.init(openPos, closePos + 1));
            node.lhs = first.id;
            node.rhs = cntRes.id;
            const id = arena.pushNode(node) orelse {
                return ExprParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, openPos));
            };
            return ExprParseResult.ok(id, closePos + 1);
        }

        elems.append(arena.allocator, first.id) catch {
            return ExprParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, openPos));
        };
        while (pos < src.len and src[pos] == ',') {
            pos = skipWhitespace(src, pos + 1);
            if (pos < src.len and src[pos] == ']') break;
            const next = parseExpr(arena, targets, src, pos, depth + 1);
            if (next.err != null) return next;
            elems.append(arena.allocator, next.id) catch {
                return ExprParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, pos));
            };
            pos = skipWhitespace(src, next.nextPos);
        }
    }

    if (pos >= src.len or src[pos] != ']') {
        return ExprParseResult.fail(ParseError.atOffset(.InvalidExpression, "expected ']' to close array literal", src, pos));
    }
    pos += 1;

    const aStart = arena.args.items.len;
    arena.args.appendSlice(arena.allocator, elems.items) catch {
        return ExprParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, openPos));
    };
    let node = ExprNode.init(.Array, Span.init(openPos, pos));
    node.argsStart = aStart;
    node.argsLen = elems.items.len;
    const id = arena.pushNode(node) orelse {
        return ExprParseResult.fail(ParseError.atOffset(.OutOfMemory, "out of memory", src, openPos));
    };
    return ExprParseResult.ok(id, pos);
}

fn looksLikeRawString(src: []const u8, pos: usize): bool {
    if (pos >= src.len or src[pos] != 'r') return false;
    let p = pos + 1;
    while (p < src.len and src[p] == '#') p += 1;
    return p < src.len and src[p] == '"';
}

fn startsWithWord(src: []const u8, pos: usize, word: []const u8): bool {
    if (!startsWithAt(src, pos, word)) return false;
    const end = pos + word.len;
    if (end < src.len and isIdentContinue(src[end])) return false;
    return true;
}

fn canStartExpr(src: []const u8, pos: usize): bool {
    if (pos >= src.len) return false;
    const c = src[pos];
    return isIdentStart(c) or isAsciiDigit(c) or c == '"' or c == '\'' or c == '(' or c == '[' or c == '!' or c == '-' or c == '*' or c == '&' or c == ':';
}
