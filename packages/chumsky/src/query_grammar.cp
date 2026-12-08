// packages/chumsky/src/query_grammar.cp — Practical chumsky grammars: Glob, URI, Duration, and Filter Expressions
// Demonstrates idiomatic chumsky combinator composition for real-world structured text parsing.

const std = @import("std");
import { isSpace, isAlpha, isDigit, isAlnum, isHexDigit, toLowerByte } from "cap:ascii";
import { SimpleSpan } from "./span.cp";
import { ParseValue } from "./extra.cp";
import { ParserEngine, Parser, ParseResult } from "./parser_core.cp";
import { just, justByte, choice } from "./primitive.cp";
import { Recursive } from "./recursive.cp";
import { Pratt, infix, prefix, assocLeft, prattAddI64, prattSubI64, prattMulI64, prattDivI64 } from "./pratt.cp";
import { whitespace, ident, keyword, int, quotedString } from "./text.cp";
import { mapParseI64 } from "./combinator_map.cp";

// ============================================================================
// 1. Glob Pattern Parser & Matcher (`*`, `?`, `**`, `[a-z]`, `{a,b}`)
// ============================================================================

/// Kind of compiled glob token.
pub enum GlobTokenKind {
    Literal,
    AnyChar,
    Star,
    DoubleStar,
    CharClass,
}

/// Single compiled glob pattern segment.
pub struct GlobToken {
    kind: GlobTokenKind,
    byte_val: u8 = 0,
    class_spec: string = "",
    negated: bool = false,
}

/// Compiled glob pattern supporting `*`, `**`, `?`, `[a-z]`, `[!a-z]`.
pub struct GlobPattern {
    tokens: std.ArrayListUnmanaged(GlobToken) = .empty,

    static fn compile(alloc: std.mem.Allocator, pattern: string): GlobPattern! {
        let g = GlobPattern{};
        errdefer g.deinit(alloc);
        let i: usize = 0;
        while (i < pattern.len) {
            const ch = pattern[i];
            if (ch == '*') {
                if (i + 1 < pattern.len && pattern[i + 1] == '*') {
                    try g.tokens.append(alloc, GlobToken{ kind: .DoubleStar });
                    i += 2;
                    while (i < pattern.len && pattern[i] == '*') : (i += 1) {}
                } else {
                    try g.tokens.append(alloc, GlobToken{ kind: .Star });
                    i += 1;
                }
            } else if (ch == '?') {
                try g.tokens.append(alloc, GlobToken{ kind: .AnyChar });
                i += 1;
            } else if (ch == '[') {
                let j = i + 1;
                let neg = false;
                if (j < pattern.len && (pattern[j] == '!' || pattern[j] == '^')) {
                    neg = true;
                    j += 1;
                }
                const spec_start = j;
                while (j < pattern.len && pattern[j] != ']') : (j += 1) {}
                if (j < pattern.len) {
                    try g.tokens.append(alloc, GlobToken{
                        kind: .CharClass,
                        class_spec: pattern[spec_start..j],
                        negated: neg,
                    });
                    i = j + 1;
                } else {
                    try g.tokens.append(alloc, GlobToken{ kind: .Literal, byte_val: '[' });
                    i += 1;
                }
            } else if (ch == '\\' && i + 1 < pattern.len) {
                try g.tokens.append(alloc, GlobToken{ kind: .Literal, byte_val: pattern[i + 1] });
                i += 2;
            } else {
                try g.tokens.append(alloc, GlobToken{ kind: .Literal, byte_val: ch });
                i += 1;
            }
        }
        return g;
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.tokens.deinit(alloc);
    }

    fn matches(path: string): bool {
        return matchGlobRec(_.tokens.items, 0, path, 0);
    }

    fn tokenCount(): usize {
        return _.tokens.items.len;
    }
}

fn matchGlobRec(toks: []const GlobToken, ti: usize, path: string, pi: usize): bool {
    if (ti == toks.len) return pi == path.len;
    const tok = toks[ti];
    switch (tok.kind) {
        .Literal => {
            if (pi >= path.len || path[pi] != tok.byte_val) return false;
            return matchGlobRec(toks, ti + 1, path, pi + 1);
        },
        .AnyChar => {
            if (pi >= path.len || path[pi] == '/') return false;
            return matchGlobRec(toks, ti + 1, path, pi + 1);
        },
        .CharClass => {
            if (pi >= path.len || path[pi] == '/') return false;
            const ok = matchGlobClass(tok.class_spec, path[pi]);
            if (tok.negated) {
                if (ok) return false;
            } else {
                if (!ok) return false;
            }
            return matchGlobRec(toks, ti + 1, path, pi + 1);
        },
        .Star => {
            let k = pi;
            while (true) {
                if (matchGlobRec(toks, ti + 1, path, k)) return true;
                if (k >= path.len || path[k] == '/') break;
                k += 1;
            }
            return false;
        },
        .DoubleStar => {
            let k = pi;
            while (true) {
                if (matchGlobRec(toks, ti + 1, path, k)) return true;
                if (k >= path.len) break;
                k += 1;
            }
            return false;
        },
    }
}

fn matchGlobClass(spec: string, b: u8): bool {
    let i: usize = 0;
    while (i < spec.len) {
        if (i + 2 < spec.len && spec[i + 1] == '-') {
            if (b >= spec[i] && b <= spec[i + 2]) return true;
            i += 3;
        } else {
            if (b == spec[i]) return true;
            i += 1;
        }
    }
    return false;
}

// ============================================================================
// 2. RFC 3986 URI Parser
// ============================================================================

/// Parsed RFC 3986 URI components (`scheme://host[:port]/path[?query][#fragment]`).
pub struct ParsedUri {
    scheme: string = "",
    host: string = "",
    port: u16? = null,
    path: string = "",
    query: string = "",
    fragment: string = "",

    fn hasAuthority(): bool {
        return _.host.len > 0;
    }

    fn hasQuery(): bool {
        return _.query.len > 0;
    }

    fn hasFragment(): bool {
        return _.fragment.len > 0;
    }
}

/// Parse an RFC 3986 URI string into its zero-copy component slices.
pub fn parseUri(source: string): ParsedUri? {
    if (source.len == 0) return null;
    let res = ParsedUri{};
    let pos: usize = 0;

    // Scheme: ALPHA *( ALPHA / DIGIT / "+" / "-" / "." ) ":"
    if (isAlpha(source[0])) {
        let s_end: usize = 1;
        while (s_end < source.len) : (s_end += 1) {
            const c = source[s_end];
            if (c == ':') {
                res.scheme = source[0..s_end];
                pos = s_end + 1;
                break;
            }
            if (!(isAlnum(c) || c == '+' || c == '-' || c == '.')) break;
        }
    }

    // Authority: "//" host [":" port]
    if (pos + 1 < source.len && source[pos] == '/' && source[pos + 1] == '/') {
        pos += 2;
        const auth_start = pos;
        while (pos < source.len && source[pos] != '/' && source[pos] != '?' && source[pos] != '#') : (pos += 1) {}
        const auth = source[auth_start..pos];
        if (colon := std.mem.lastIndexOfScalar(u8, auth, ':')) {
            res.host = auth[0..colon];
            const port_str = auth[colon + 1 ..];
            if (port_str.len > 0) {
                res.port = std.fmt.parseInt(u16, port_str, 10) catch return null;
            }
        } else {
            res.host = auth;
        }
    }

    // Path
    const path_start = pos;
    while (pos < source.len && source[pos] != '?' && source[pos] != '#') : (pos += 1) {}
    res.path = source[path_start..pos];

    // Query
    if (pos < source.len && source[pos] == '?') {
        pos += 1;
        const q_start = pos;
        while (pos < source.len && source[pos] != '#') : (pos += 1) {}
        res.query = source[q_start..pos];
    }

    // Fragment
    if (pos < source.len && source[pos] == '#') {
        pos += 1;
        res.fragment = source[pos..];
    }

    return res;
}

// ============================================================================
// 3. Human Duration Parser (`"1h30m"`, `"250ms"`, `"2d4h"`, `"500us"`)
// ============================================================================

/// Parsed duration expressed in nanoseconds.
pub struct ParsedDuration {
    nanos: u64 = 0,

    fn asMicros(): u64 { return _.nanos / 1000; }
    fn asMillis(): u64 { return _.nanos / 1_000_000; }
    fn asSecs(): u64 { return _.nanos / 1_000_000_000; }
}

/// Parse a compound human-readable duration string (e.g. `"1h30m15s"`, `"250ms"`, `"100ns"`).
pub fn parseDuration(source: string): ParsedDuration? {
    if (source.len == 0) return null;
    let total_ns: u64 = 0;
    let pos: usize = 0;
    let parts: usize = 0;
    while (pos < source.len) {
        while (pos < source.len && isSpace(source[pos])) : (pos += 1) {}
        if (pos >= source.len) break;
        const num_start = pos;
        let val: u64 = 0;
        while (pos < source.len && isDigit(source[pos])) : (pos += 1) {
            val = val * 10 + u64(source[pos] - '0');
        }
        if (pos == num_start) return null;
        const unit_start = pos;
        while (pos < source.len && isAlpha(source[pos])) : (pos += 1) {}
        const unit = source[unit_start..pos];
        if (unit.len == 0) return null;
        const mult: u64 = if (std.mem.eql(u8, unit, "ns")) 1
            else if (std.mem.eql(u8, unit, "us")) 1000
            else if (std.mem.eql(u8, unit, "ms")) 1_000_000
            else if (std.mem.eql(u8, unit, "s")) 1_000_000_000
            else if (std.mem.eql(u8, unit, "m")) 60 * 1_000_000_000
            else if (std.mem.eql(u8, unit, "h")) 3600 * 1_000_000_000
            else if (std.mem.eql(u8, unit, "d")) 86400 * 1_000_000_000
            else return null;
        total_ns += val * mult;
        parts += 1;
    }
    if (parts == 0) return null;
    return ParsedDuration{ nanos: total_ns };
}

// ============================================================================
// 4. Boolean Logic & Comparison Expression Parser (chumsky Pratt + keywords)
// ============================================================================

/// Build a boolean logic expression parser supporting `true`, `false`, `not`, `and`, `or`, and `(...)`.
pub fn buildBoolExprParser(engine: *ParserEngine): Parser! {
    let expr_rec = try Recursive.declare(engine, "bool_expr");
    const expr_ref = expr_rec.asParser();

    const ws = try whitespace(engine);
    const raw_t = try keyword(engine, "true");
    const t_lit = try raw_t.to(.Bool(true));
    const raw_f = try keyword(engine, "false");
    const f_lit = try raw_f.to(.Bool(false));
    const raw_lp = try justByte(engine, '(');
    const lp = try raw_lp.paddedBy(ws);
    const raw_rp = try justByte(engine, ')');
    const rp = try raw_rp.paddedBy(ws);
    const parens = try expr_ref.delimitedBy(lp, rp);

    const atoms: [3]Parser = [t_lit, f_lit, parens];
    const atom_choice = try choice(engine, atoms[0..3]);
    const atom = try atom_choice.paddedBy(ws);

    const raw_or = try keyword(engine, "or");
    const op_or = try raw_or.paddedBy(ws);
    const raw_and = try keyword(engine, "and");
    const op_and = try raw_and.paddedBy(ws);
    const raw_not = try keyword(engine, "not");
    const op_not = try raw_not.paddedBy(ws);

    let builder = Pratt.init(atom);
    defer builder.deinit(engine.alloc);
    try builder.addInfix(engine.alloc, infix(assocLeft(10), op_or, evalBoolOr));
    try builder.addInfix(engine.alloc, infix(assocLeft(20), op_and, evalBoolAnd));
    try builder.addPrefix(engine.alloc, prefix(30, op_not, evalBoolNot));

    const body = try builder.build(engine);
    expr_rec.define(body);
    return expr_rec.asParser().labelled("boolean expression");
}

fn evalBoolOr(alloc: std.mem.Allocator, lhs: ParseValue, op: ParseValue, rhs: ParseValue): ParseValue ! anyerror {
    let a = lhs;
    let o = op;
    let b = rhs;
    defer a.deinit(alloc);
    defer o.deinit(alloc);
    defer b.deinit(alloc);
    return .Bool((a.asBool() ?? false) || (b.asBool() ?? false));
}

fn evalBoolAnd(alloc: std.mem.Allocator, lhs: ParseValue, op: ParseValue, rhs: ParseValue): ParseValue ! anyerror {
    let a = lhs;
    let o = op;
    let b = rhs;
    defer a.deinit(alloc);
    defer o.deinit(alloc);
    defer b.deinit(alloc);
    return .Bool((a.asBool() ?? false) && (b.asBool() ?? false));
}

fn evalBoolNot(alloc: std.mem.Allocator, op: ParseValue, rhs: ParseValue): ParseValue ! anyerror {
    let o = op;
    let b = rhs;
    defer o.deinit(alloc);
    defer b.deinit(alloc);
    return .Bool(!(b.asBool() ?? false));
}
