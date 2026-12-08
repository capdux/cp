// packages/chumsky/src/ebnf.cp — EBNF grammar parser & dynamic compiler targeting ParserEngine
// Parses EBNF rules (`name = expr ;`) and compiles them directly into executable chumsky Parser nodes.

const std = @import("std");
import { isSpace, isAlpha, isAlnum } from "cap:ascii";
import { SimpleSpan } from "./span.cp";
import { RepeatBounds, ContainerKind } from "./container.cp";
import { ParserEngine, Parser } from "./parser_core.cp";
import { just, justByte, oneOfRange, anyToken, endOfInput, empty, choice, group } from "./primitive.cp";
import { Recursive } from "./recursive.cp";

/// Kind of EBNF expression node.
pub enum EbnfExprKind {
    Literal,
    CharRange,
    RuleRef,
    AnyChar,
    Seq,
    Alt,
    ZeroOrMore,
    OneOrMore,
    Optional,
    Negated,
}

/// AST node for an EBNF grammar expression.
pub struct EbnfExpr {
    kind: EbnfExprKind,
    text: string = "",
    lo: u8 = 0,
    hi: u8 = 0,
    child_a: usize = 0,
    children_start: usize = 0,
    children_len: usize = 0,
    span: SimpleSpan = SimpleSpan{},
}

/// Named EBNF production rule (`name = body ;`).
pub struct EbnfRule {
    name: string,
    body_expr: usize,
    span: SimpleSpan,
}

/// Parsed EBNF grammar specification ready to compile into a `ParserEngine`.
pub struct EbnfGrammar {
    exprs: std.ArrayListUnmanaged(EbnfExpr) = .empty,
    child_ids: std.ArrayListUnmanaged(usize) = .empty,
    rules: std.ArrayListUnmanaged(EbnfRule) = .empty,

    static fn init(): EbnfGrammar {
        return EbnfGrammar{};
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.exprs.deinit(alloc);
        _.child_ids.deinit(alloc);
        _.rules.deinit(alloc);
    }

    fn ruleCount(): usize {
        return _.rules.items.len;
    }

    fn findRule(rule_name: string): usize? {
        let i: usize = 0;
        while (i < _.rules.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.rules.items[i].name, rule_name)) return i;
        }
        return null;
    }

    /// Parse an EBNF grammar specification string into an `EbnfGrammar`.
    static fn parse(alloc: std.mem.Allocator, source: string): EbnfGrammar?! {
        let g = EbnfGrammar.init();
        errdefer g.deinit(alloc);
        let pos: usize = 0;
        skipWsAndComments(source, *pos);
        while (pos < source.len) {
            const rule_start = pos;
            const name_opt = readIdent(source, *pos);
            if (name_opt == null) {
                g.deinit(alloc);
                return null;
            }
            const rname = name_opt.?;
            skipWsAndComments(source, *pos);
            if (pos >= source.len || source[pos] != '=') {
                g.deinit(alloc);
                return null;
            }
            pos += 1;
            skipWsAndComments(source, *pos);
            const body_opt = try parseAlt(alloc, *g, source, *pos);
            if (body_opt == null) {
                g.deinit(alloc);
                return null;
            }
            const body_id = body_opt.?;
            skipWsAndComments(source, *pos);
            if (pos < source.len && source[pos] == ';') {
                pos += 1;
            }
            try g.rules.append(alloc, EbnfRule{
                name: rname,
                body_expr: body_id,
                span: SimpleSpan.new(rule_start, pos),
            });
            skipWsAndComments(source, *pos);
        }
        return g;
    }

    /// Compile this EBNF grammar into `engine` and return the `Parser` for `entry_rule`.
    fn compile(alloc: std.mem.Allocator, engine: *ParserEngine, entry_rule: string): Parser?! {
        const entry_idx = _.findRule(entry_rule) ?? return null;
        // Pre-declare recursive slots for all rules so forward & mutual recursion works
        let slots = try alloc.alloc(Recursive, _.rules.items.len);
        defer alloc.free(slots);
        let i: usize = 0;
        while (i < _.rules.items.len) : (i += 1) {
            slots[i] = try Recursive.declare(engine, _.rules.items[i].name);
        }
        // Compile each rule body and define its slot
        i = 0;
        while (i < _.rules.items.len) : (i += 1) {
            const body_p = try _.compileExpr(alloc, engine, _.rules.items[i].body_expr, slots);
            slots[i].define(body_p);
        }
        return slots[entry_idx].asParser();
    }

    fn compileExpr(alloc: std.mem.Allocator, engine: *ParserEngine, expr_id: usize, slots: []const Recursive): Parser! {
        const e = _.exprs.items[expr_id];
        return switch (e.kind) {
            .Literal => just(engine, e.text),
            .CharRange => oneOfRange(engine, e.lo, e.hi),
            .AnyChar => anyToken(engine),
            .RuleRef => {
                if (idx := _.findRule(e.text)) {
                    return slots[idx].asParser();
                }
                return empty(engine);
            },
            .ZeroOrMore => {
                const inner = try _.compileExpr(alloc, engine, e.child_a, slots);
                return inner.repeated(RepeatBounds.zeroOrMore(), .List);
            },
            .OneOrMore => {
                const inner = try _.compileExpr(alloc, engine, e.child_a, slots);
                return inner.repeated(RepeatBounds.oneOrMore(), .List);
            },
            .Optional => {
                const inner = try _.compileExpr(alloc, engine, e.child_a, slots);
                return inner.orNot();
            },
            .Negated => {
                const inner = try _.compileExpr(alloc, engine, e.child_a, slots);
                return inner.notParser();
            },
            .Seq => {
                let parts: std.ArrayListUnmanaged(Parser) = .empty;
                defer parts.deinit(alloc);
                let k: usize = 0;
                while (k < e.children_len) : (k += 1) {
                    const cid = _.child_ids.items[e.children_start + k];
                    try parts.append(alloc, try _.compileExpr(alloc, engine, cid, slots));
                }
                if (parts.items.len == 1) return parts.items[0];
                return group(engine, parts.items);
            },
            .Alt => {
                let parts: std.ArrayListUnmanaged(Parser) = .empty;
                defer parts.deinit(alloc);
                let k: usize = 0;
                while (k < e.children_len) : (k += 1) {
                    const cid = _.child_ids.items[e.children_start + k];
                    try parts.append(alloc, try _.compileExpr(alloc, engine, cid, slots));
                }
                if (parts.items.len == 1) return parts.items[0];
                return choice(engine, parts.items);
            },
        };
    }
}

fn skipWsAndComments(src: string, pos: *usize) {
    while (pos.* < src.len) {
        if (isSpace(src[pos.*])) {
            pos.* += 1;
            continue;
        }
        if (pos.* + 1 < src.len && src[pos.*] == '/' && src[pos.* + 1] == '/') {
            pos.* += 2;
            while (pos.* < src.len && src[pos.*] != '\n') : (pos.* += 1) {}
            continue;
        }
        break;
    }
}

fn readIdent(src: string, pos: *usize): string? {
    const start = pos.*;
    if (pos.* >= src.len || !(isAlpha(src[pos.*]) || src[pos.*] == '_')) return null;
    pos.* += 1;
    while (pos.* < src.len && (isAlnum(src[pos.*]) || src[pos.*] == '_')) : (pos.* += 1) {}
    return src[start..pos.*];
}

fn parseAlt(alloc: std.mem.Allocator, g: *EbnfGrammar, src: string, pos: *usize): usize?! {
    let branches: std.ArrayListUnmanaged(usize) = .empty;
    defer branches.deinit(alloc);
    const first = (try parseSeq(alloc, g, src, pos)) ?? return null;
    try branches.append(alloc, first);
    while (true) {
        skipWsAndComments(src, pos);
        if (pos.* < src.len && src[pos.*] == '|') {
            pos.* += 1;
            skipWsAndComments(src, pos);
            const next_b = (try parseSeq(alloc, g, src, pos)) ?? return null;
            try branches.append(alloc, next_b);
        } else {
            break;
        }
    }
    if (branches.items.len == 1) return branches.items[0];
    const start_c = g.child_ids.items.len;
    try g.child_ids.appendSlice(alloc, branches.items);
    const eid = g.exprs.items.len;
    try g.exprs.append(alloc, EbnfExpr{
        kind: .Alt,
        children_start: start_c,
        children_len: branches.items.len,
    });
    return eid;
}

fn parseSeq(alloc: std.mem.Allocator, g: *EbnfGrammar, src: string, pos: *usize): usize?! {
    let items: std.ArrayListUnmanaged(usize) = .empty;
    defer items.deinit(alloc);
    while (true) {
        skipWsAndComments(src, pos);
        if (pos.* >= src.len || src[pos.*] == ';' || src[pos.*] == '|' || src[pos.*] == ')') break;
        const item = (try parsePostfix(alloc, g, src, pos)) ?? break;
        try items.append(alloc, item);
    }
    if (items.items.len == 0) return null;
    if (items.items.len == 1) return items.items[0];
    const start_c = g.child_ids.items.len;
    try g.child_ids.appendSlice(alloc, items.items);
    const eid = g.exprs.items.len;
    try g.exprs.append(alloc, EbnfExpr{
        kind: .Seq,
        children_start: start_c,
        children_len: items.items.len,
    });
    return eid;
}

fn parsePostfix(alloc: std.mem.Allocator, g: *EbnfGrammar, src: string, pos: *usize): usize?! {
    skipWsAndComments(src, pos);
    if (pos.* < src.len && src[pos.*] == '!') {
        pos.* += 1;
        const inner = (try parseAtom(alloc, g, src, pos)) ?? return null;
        const eid = g.exprs.items.len;
        try g.exprs.append(alloc, EbnfExpr{ kind: .Negated, child_a: inner });
        return eid;
    }
    let expr_id = (try parseAtom(alloc, g, src, pos)) ?? return null;
    while (pos.* < src.len) {
        const ch = src[pos.*];
        if (ch == '*') {
            pos.* += 1;
            const eid = g.exprs.items.len;
            try g.exprs.append(alloc, EbnfExpr{ kind: .ZeroOrMore, child_a: expr_id });
            expr_id = eid;
        } else if (ch == '+') {
            pos.* += 1;
            const eid = g.exprs.items.len;
            try g.exprs.append(alloc, EbnfExpr{ kind: .OneOrMore, child_a: expr_id });
            expr_id = eid;
        } else if (ch == '?') {
            pos.* += 1;
            const eid = g.exprs.items.len;
            try g.exprs.append(alloc, EbnfExpr{ kind: .Optional, child_a: expr_id });
            expr_id = eid;
        } else {
            break;
        }
    }
    return expr_id;
}

fn parseAtom(alloc: std.mem.Allocator, g: *EbnfGrammar, src: string, pos: *usize): usize?! {
    skipWsAndComments(src, pos);
    if (pos.* >= src.len) return null;
    const ch = src[pos.*];
    if (ch == '(') {
        pos.* += 1;
        const inner = (try parseAlt(alloc, g, src, pos)) ?? return null;
        skipWsAndComments(src, pos);
        if (pos.* < src.len && src[pos.*] == ')') pos.* += 1;
        return inner;
    }
    if (ch == '.') {
        pos.* += 1;
        const eid = g.exprs.items.len;
        try g.exprs.append(alloc, EbnfExpr{ kind: .AnyChar });
        return eid;
    }
    if (ch == '"') {
        pos.* += 1;
        const lit_start = pos.*;
        while (pos.* < src.len && src[pos.*] != '"') : (pos.* += 1) {}
        const lit = src[lit_start..pos.*];
        if (pos.* < src.len && src[pos.*] == '"') pos.* += 1;
        const eid = g.exprs.items.len;
        try g.exprs.append(alloc, EbnfExpr{ kind: .Literal, text: lit });
        return eid;
    }
    if (ch == '\'' && pos.* + 2 < src.len && src[pos.* + 2] == '\'') {
        const lo = src[pos.* + 1];
        pos.* += 3;
        if (pos.* + 4 < src.len && src[pos.*] == '.' && src[pos.* + 1] == '.' && src[pos.* + 2] == '\'' && src[pos.* + 4] == '\'') {
            const hi = src[pos.* + 3];
            pos.* += 5;
            const eid = g.exprs.items.len;
            try g.exprs.append(alloc, EbnfExpr{ kind: .CharRange, lo: lo, hi: hi });
            return eid;
        }
        const eid = g.exprs.items.len;
        try g.exprs.append(alloc, EbnfExpr{ kind: .CharRange, lo: lo, hi: lo });
        return eid;
    }
    if (id_name := readIdent(src, pos)) {
        const eid = g.exprs.items.len;
        try g.exprs.append(alloc, EbnfExpr{ kind: .RuleRef, text: id_name });
        return eid;
    }
    return null;
}
