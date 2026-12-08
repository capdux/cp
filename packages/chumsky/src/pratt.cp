// packages/chumsky/src/pratt.cp — Pratt operator-precedence parser (chumsky::pratt)
// Faithful port of chumsky@0.14.2 src/pratt.rs:
// Associativity, left, right, none, OperatorResult, Infix, Prefix, Postfix, BoxedOperator, Pratt.

const std = @import("std");
import { ParseValue } from "./extra.cp";
import {
    ParserEngine,
    ParserNode,
    Parser,
    PrattOpKind,
    PrattOpEntry,
    PrattInfixCallback,
    PrattUnaryCallback,
} from "./parser_core.cp";

/// Operator associativity and precedence level (`chumsky::pratt::Associativity`).
pub enum Associativity {
    Left: u16,
    Right: u16,
    None: u16,

    fn precedence(): u16 {
        return switch (_) {
            .Left p => p,
            .Right p => p,
            .None p => p,
        };
    }

    fn isLeft(): bool {
        return switch (_) {
            .Left => true,
            else => false,
        };
    }

    fn isRight(): bool {
        return switch (_) {
            .Right => true,
            else => false,
        };
    }

    fn isNone(): bool {
        return switch (_) {
            .None => true,
            else => false,
        };
    }

    fn toOpKind(): PrattOpKind {
        return switch (_) {
            .Left => .InfixLeft,
            .Right => .InfixRight,
            .None => .InfixNone,
        };
    }
}

/// Construct left-associative infix precedence (`chumsky::pratt::left`).
pub fn assocLeft(precedence: u16): Associativity {
    return .Left(precedence);
}

/// Construct right-associative infix precedence (`chumsky::pratt::right`).
pub fn assocRight(precedence: u16): Associativity {
    return .Right(precedence);
}

/// Construct non-associative infix precedence (`chumsky::pratt::none`).
pub fn assocNone(precedence: u16): Associativity {
    return .None(precedence);
}

/// Outcome of attempting to apply an operator in Pratt parsing (`chumsky::pratt::OperatorResult`).
pub enum OperatorResult {
    /// Operator matched and produced an updated expression value.
    Ok: ParseValue,
    /// Operator did not match at current position (try next operator).
    NoMatch,
    /// Operator matched but failed while parsing its operand.
    Err,

    fn isOk(): bool {
        return switch (_) {
            .Ok => true,
            else => false,
        };
    }
}

/// Infix binary operator descriptor (`chumsky::pratt::Infix`).
pub struct Infix {
    assoc: Associativity,
    op_parser: Parser,
    fold_cb: PrattInfixCallback? = null,
    tag: string = "infix",

    static fn init(assoc: Associativity, op_parser: Parser, cb: PrattInfixCallback?): Infix {
        return Infix{
            assoc: assoc,
            op_parser: op_parser,
            fold_cb: cb,
            tag: "infix",
        };
    }

    fn withTag(t: string): Infix {
        let copy = _.*;
        copy.tag = t;
        return copy;
    }

    fn toEntry(): PrattOpEntry {
        return PrattOpEntry{
            kind: _.assoc.toOpKind(),
            precedence: _.assoc.precedence(),
            op_parser_id: _.op_parser.id,
            infix_cb: _.fold_cb,
            unary_cb: null,
            tag: _.tag,
        };
    }
}

/// Prefix unary operator descriptor (`chumsky::pratt::Prefix`).
pub struct Prefix {
    precedence: u16,
    op_parser: Parser,
    fold_cb: PrattUnaryCallback? = null,
    tag: string = "prefix",

    static fn init(precedence: u16, op_parser: Parser, cb: PrattUnaryCallback?): Prefix {
        return Prefix{
            precedence: precedence,
            op_parser: op_parser,
            fold_cb: cb,
            tag: "prefix",
        };
    }

    fn withTag(t: string): Prefix {
        let copy = _.*;
        copy.tag = t;
        return copy;
    }

    fn toEntry(): PrattOpEntry {
        return PrattOpEntry{
            kind: .Prefix,
            precedence: _.precedence,
            op_parser_id: _.op_parser.id,
            infix_cb: null,
            unary_cb: _.fold_cb,
            tag: _.tag,
        };
    }
}

/// Postfix unary operator descriptor (`chumsky::pratt::Postfix`).
pub struct Postfix {
    precedence: u16,
    op_parser: Parser,
    fold_cb: PrattUnaryCallback? = null,
    tag: string = "postfix",

    static fn init(precedence: u16, op_parser: Parser, cb: PrattUnaryCallback?): Postfix {
        return Postfix{
            precedence: precedence,
            op_parser: op_parser,
            fold_cb: cb,
            tag: "postfix",
        };
    }

    fn withTag(t: string): Postfix {
        let copy = _.*;
        copy.tag = t;
        return copy;
    }

    fn toEntry(): PrattOpEntry {
        return PrattOpEntry{
            kind: .Postfix,
            precedence: _.precedence,
            op_parser_id: _.op_parser.id,
            infix_cb: null,
            unary_cb: _.fold_cb,
            tag: _.tag,
        };
    }
}

/// Unified operator entry for constructing Pratt operator tables (`chumsky::pratt::Boxed`).
pub struct Operator {
    entry: PrattOpEntry,

    static fn fromInfix(op: Infix): Operator {
        return Operator{ entry: op.toEntry() };
    }

    static fn fromPrefix(op: Prefix): Operator {
        return Operator{ entry: op.toEntry() };
    }

    static fn fromPostfix(op: Postfix): Operator {
        return Operator{ entry: op.toEntry() };
    }

    fn precedence(): u16 {
        return _.entry.precedence;
    }
}

/// Pratt operator-precedence parser builder (`chumsky::pratt::Pratt`).
pub struct Pratt {
    atom: Parser,
    ops: std.ArrayListUnmanaged(PrattOpEntry) = .empty,
    name: string = "pratt",

    static fn init(atom: Parser): Pratt {
        return Pratt{
            atom: atom,
            ops: .empty,
            name: "pratt",
        };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.ops.deinit(alloc);
    }

    fn addInfix(*_, alloc: std.mem.Allocator, op: Infix)! {
        try _.ops.append(alloc, op.toEntry());
    }

    fn addPrefix(*_, alloc: std.mem.Allocator, op: Prefix)! {
        try _.ops.append(alloc, op.toEntry());
    }

    fn addPostfix(*_, alloc: std.mem.Allocator, op: Postfix)! {
        try _.ops.append(alloc, op.toEntry());
    }

    fn addOperator(*_, alloc: std.mem.Allocator, op: Operator)! {
        try _.ops.append(alloc, op.entry);
    }

    /// Compile this Pratt operator table into a `Parser` node inside `engine`.
    fn build(engine: *ParserEngine): Parser! {
        const range = try engine.appendPrattOps(_.ops.items);
        const id = try engine.addNode(ParserNode{
            kind: .Pratt,
            name: _.name,
            child_a: _.atom.id,
            pratt_ops_start: range.start,
            pratt_ops_len: range.len,
        });
        return engine.parserOf(id);
    }

    fn operatorCount(): usize {
        return _.ops.items.len;
    }
}

// --- Top-level chumsky::pratt constructor functions ---

pub fn infix(assoc: Associativity, op_parser: Parser, cb: PrattInfixCallback?): Infix {
    return Infix.init(assoc, op_parser, cb);
}

pub fn prefix(precedence: u16, op_parser: Parser, cb: PrattUnaryCallback?): Prefix {
    return Prefix.init(precedence, op_parser, cb);
}

pub fn postfix(precedence: u16, op_parser: Parser, cb: PrattUnaryCallback?): Postfix {
    return Postfix.init(precedence, op_parser, cb);
}

pub fn pratt(engine: *ParserEngine, atom: Parser, ops: []const Operator): Parser! {
    let entries: std.ArrayListUnmanaged(PrattOpEntry) = .empty;
    defer entries.deinit(engine.alloc);
    let i: usize = 0;
    while (i < ops.len) : (i += 1) {
        try entries.append(engine.alloc, ops[i].entry);
    }
    const range = try engine.appendPrattOps(entries.items);
    const id = try engine.addNode(ParserNode{
        kind: .Pratt,
        name: "pratt",
        child_a: atom.id,
        pratt_ops_start: range.start,
        pratt_ops_len: range.len,
    });
    return engine.parserOf(id);
}

// --- Standard arithmetic Pratt evaluation callbacks ---

pub fn prattAddI64(alloc: std.mem.Allocator, lhs: ParseValue, op: ParseValue, rhs: ParseValue): ParseValue ! anyerror {
    let a = lhs;
    let o = op;
    let b = rhs;
    defer a.deinit(alloc);
    defer o.deinit(alloc);
    defer b.deinit(alloc);
    return .Int((a.asInt() ?? 0) + (b.asInt() ?? 0));
}

pub fn prattSubI64(alloc: std.mem.Allocator, lhs: ParseValue, op: ParseValue, rhs: ParseValue): ParseValue ! anyerror {
    let a = lhs;
    let o = op;
    let b = rhs;
    defer a.deinit(alloc);
    defer o.deinit(alloc);
    defer b.deinit(alloc);
    return .Int((a.asInt() ?? 0) - (b.asInt() ?? 0));
}

pub fn prattMulI64(alloc: std.mem.Allocator, lhs: ParseValue, op: ParseValue, rhs: ParseValue): ParseValue ! anyerror {
    let a = lhs;
    let o = op;
    let b = rhs;
    defer a.deinit(alloc);
    defer o.deinit(alloc);
    defer b.deinit(alloc);
    return .Int((a.asInt() ?? 0) * (b.asInt() ?? 0));
}

pub fn prattDivI64(alloc: std.mem.Allocator, lhs: ParseValue, op: ParseValue, rhs: ParseValue): ParseValue ! anyerror {
    let a = lhs;
    let o = op;
    let b = rhs;
    defer a.deinit(alloc);
    defer o.deinit(alloc);
    defer b.deinit(alloc);
    const denom = b.asInt() ?? 1;
    if (denom == 0) return .Int(0);
    return .Int(@divTrunc(a.asInt() ?? 0, denom));
}

pub fn prattPowI64(alloc: std.mem.Allocator, lhs: ParseValue, op: ParseValue, rhs: ParseValue): ParseValue ! anyerror {
    let a = lhs;
    let o = op;
    let b = rhs;
    defer a.deinit(alloc);
    defer o.deinit(alloc);
    defer b.deinit(alloc);
    const base = a.asInt() ?? 0;
    const exp = b.asInt() ?? 0;
    if (exp < 0) return .Int(0);
    let result: i64 = 1;
    let e: i64 = 0;
    while (e < exp) : (e += 1) {
        result *= base;
    }
    return .Int(result);
}

pub fn prattNegI64(alloc: std.mem.Allocator, op: ParseValue, rhs: ParseValue): ParseValue ! anyerror {
    let o = op;
    let b = rhs;
    defer o.deinit(alloc);
    defer b.deinit(alloc);
    return .Int(-(b.asInt() ?? 0));
}

pub fn prattFactorialI64(alloc: std.mem.Allocator, lhs: ParseValue, op: ParseValue): ParseValue ! anyerror {
    let a = lhs;
    let o = op;
    defer a.deinit(alloc);
    defer o.deinit(alloc);
    const n = a.asInt() ?? 0;
    if (n <= 1) return .Int(1);
    let acc: i64 = 1;
    let k: i64 = 2;
    while (k <= n) : (k += 1) {
        acc *= k;
    }
    return .Int(acc);
}
