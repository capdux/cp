// Source: crates.io/peg@0.8.6 (https://github.com/kevinmehall/rust-peg, MIT) | Upstream LOC: 400 -> CP LOC: 394 (98.5%)
// Parsing Expression Grammar (PEG) runtime re-exports & recursive-descent PEG grammar engine.

const std = @import("std");
import * as runtime from "../../peg-runtime/src/index.cp";

export { runtime };

pub const Matched = runtime.Matched;
pub const RuleResult = runtime.RuleResult;
pub const LineCol = runtime.LineCol;
pub const ExpectedSet = runtime.ExpectedSet;

pub const PegError = error{
    ParseFailed,
    UnknownRule,
    InvalidGrammar,
    OutOfMemory,
};

pub const CharRange = struct {
    pub start: u8,
    pub end: u8,

    pub static fn single(ch: u8): CharRange {
        return CharRange{ .start = ch, .end = ch };
    }

    pub static fn range(start: u8, end: u8): CharRange {
        return CharRange{ .start = start, .end = end };
    }

    pub fn contains(ch: u8): bool {
        return ch >= _.start and ch <= _.end;
    }
};

pub const ExprKind = enum {
    literal,
    char_class,
    any_char,
    eof,
    rule_ref,
    sequence,
    choice,
    optional,
    repeat,
    delimited,
    pos_lookahead,
    neg_lookahead,
    quiet,
    expected,
};

pub const Expr = struct {
    pub kind: ExprKind,
    pub text: []const u8 = "",
    pub ranges: []const CharRange = &.{},
    pub inverted: bool = false,
    pub children: []const usize = &.{},
    pub child: usize = 0,
    pub delim: usize = 0,
    pub min_rep: usize = 0,
    pub max_rep: usize? = null,
};

pub const ParseOutcome = struct {
    pub matched: bool,
    pub end_pos: usize,
    pub farthest_pos: usize,
    pub expected_label: []const u8,
    pub location: LineCol,

    pub fn slice(input: []const u8): []const u8 {
        if (!_.matched or _.end_pos > input.len) return "";
        return input[0.._.end_pos];
    }
};

pub struct Grammar {
    pub allocator: std.mem.Allocator,
    pub exprs: std.ArrayListUnmanaged(Expr),
    pub rules: std.StringHashMapUnmanaged(usize),
    pub trace_enabled: bool,

    pub static fn init(allocator: std.mem.Allocator): Grammar {
        return Grammar{
            .allocator = allocator,
            .exprs = std.ArrayListUnmanaged(Expr).empty,
            .rules = .{},
            .trace_enabled = false,
        };
    }

    pub fn deinit(*_) {
        _.exprs.deinit(_.allocator);
        _.rules.deinit(_.allocator);
    }

    pub fn addExpr(*_, expr: Expr): !usize {
        const id = _.exprs.items.len;
        try _.exprs.append(_.allocator, expr);
        return id;
    }

    pub fn literal(*_, text: []const u8): !usize {
        return _.addExpr(Expr{ .kind = .literal, .text = text });
    }

    pub fn charClass(*_, ranges: []const CharRange, inverted: bool): !usize {
        return _.addExpr(Expr{ .kind = .char_class, .ranges = ranges, .inverted = inverted });
    }

    pub fn anyChar(*_): !usize {
        return _.addExpr(Expr{ .kind = .any_char });
    }

    pub fn eof(*_): !usize {
        return _.addExpr(Expr{ .kind = .eof });
    }

    pub fn ruleRef(*_, name: []const u8): !usize {
        return _.addExpr(Expr{ .kind = .rule_ref, .text = name });
    }

    pub fn sequence(*_, children: []const usize): !usize {
        return _.addExpr(Expr{ .kind = .sequence, .children = children });
    }

    pub fn choice(*_, children: []const usize): !usize {
        return _.addExpr(Expr{ .kind = .choice, .children = children });
    }

    pub fn optional(*_, child: usize): !usize {
        return _.addExpr(Expr{ .kind = .optional, .child = child });
    }

    pub fn zeroOrMore(*_, child: usize): !usize {
        return _.addExpr(Expr{ .kind = .repeat, .child = child, .min_rep = 0, .max_rep = null });
    }

    pub fn oneOrMore(*_, child: usize): !usize {
        return _.addExpr(Expr{ .kind = .repeat, .child = child, .min_rep = 1, .max_rep = null });
    }

    pub fn repeatRange(*_, child: usize, min_rep: usize, max_rep: usize?): !usize {
        return _.addExpr(Expr{ .kind = .repeat, .child = child, .min_rep = min_rep, .max_rep = max_rep });
    }

    pub fn delimited(*_, item: usize, delim: usize, min_rep: usize, max_rep: usize?): !usize {
        return _.addExpr(Expr{
            .kind = .delimited,
            .child = item,
            .delim = delim,
            .min_rep = min_rep,
            .max_rep = max_rep,
        });
    }

    pub fn posLookahead(*_, child: usize): !usize {
        return _.addExpr(Expr{ .kind = .pos_lookahead, .child = child });
    }

    pub fn negLookahead(*_, child: usize): !usize {
        return _.addExpr(Expr{ .kind = .neg_lookahead, .child = child });
    }

    pub fn quiet(*_, child: usize): !usize {
        return _.addExpr(Expr{ .kind = .quiet, .child = child });
    }

    pub fn expected(*_, label: []const u8): !usize {
        return _.addExpr(Expr{ .kind = .expected, .text = label });
    }

    pub fn defineRule(*_, name: []const u8, expr_id: usize): !void {
        try _.rules.put(_.allocator, name, expr_id);
    }

    pub fn getRule(name: []const u8): usize? {
        return _.rules.get(name);
    }

    pub fn parseRule(rule_name: []const u8, input: []const u8, require_eof: bool): !ParseOutcome {
        const root_id = _.rules.get(rule_name) orelse return PegError.UnknownRule;
        let state = EvalState{
            .grammar = &_,
            .input = input,
            .farthest_pos = 0,
            .expected_label = "",
            .quiet_depth = 0,
        };
        if (end_pos := state.eval(root_id, 0)) {
            if (require_eof and end_pos != input.len) {
                state.recordExpected(end_pos, "EOF");
                return ParseOutcome{
                    .matched = false,
                    .end_pos = end_pos,
                    .farthest_pos = state.farthest_pos,
                    .expected_label = state.expected_label,
                    .location = computeLineCol(input, state.farthest_pos),
                };
            }
            return ParseOutcome{
                .matched = true,
                .end_pos = end_pos,
                .farthest_pos = state.farthest_pos,
                .expected_label = "",
                .location = computeLineCol(input, end_pos),
            };
        }
        return ParseOutcome{
            .matched = false,
            .end_pos = 0,
            .farthest_pos = state.farthest_pos,
            .expected_label = state.expected_label,
            .location = computeLineCol(input, state.farthest_pos),
        };
    }
}

struct EvalState {
    pub grammar: *const Grammar,
    pub input: []const u8,
    pub farthest_pos: usize,
    pub expected_label: []const u8,
    pub quiet_depth: usize,

    pub fn recordExpected(*_, pos: usize, label: []const u8) {
        if (_.quiet_depth > 0) return;
        if (pos >= _.farthest_pos) {
            _.farthest_pos = pos;
            _.expected_label = label;
        }
    }

    pub fn eval(*_, expr_id: usize, pos: usize): usize? {
        if (expr_id >= _.grammar.exprs.items.len) return null;
        const expr = _.grammar.exprs.items[expr_id];
        switch (expr.kind) {
            .literal => {
                if (pos + expr.text.len <= _.input.len and
                    std.mem.eql(u8, _.input[pos .. pos + expr.text.len], expr.text))
                {
                    return pos + expr.text.len;
                }
                _.recordExpected(pos, expr.text);
                return null;
            },
            .char_class => {
                if (pos >= _.input.len) {
                    _.recordExpected(pos, "character");
                    return null;
                }
                const ch = _.input[pos];
                let hit = false;
                let i: usize = 0;
                while (i < expr.ranges.len) {
                    if (expr.ranges[i].contains(ch)) {
                        hit = true;
                        break;
                    }
                    i += 1;
                }
                const matched = if (expr.inverted) !hit else hit;
                if (matched) return pos + 1;
                _.recordExpected(pos, "character class");
                return null;
            },
            .any_char => {
                if (pos < _.input.len) return pos + 1;
                _.recordExpected(pos, "any character");
                return null;
            },
            .eof => {
                if (pos == _.input.len) return pos;
                _.recordExpected(pos, "EOF");
                return null;
            },
            .rule_ref => {
                if (target := _.grammar.rules.get(expr.text)) {
                    return _.eval(target, pos);
                }
                _.recordExpected(pos, expr.text);
                return null;
            },
            .sequence => {
                let cur = pos;
                let i: usize = 0;
                while (i < expr.children.len) {
                    if (next_pos := _.eval(expr.children[i], cur)) {
                        cur = next_pos;
                    } else {
                        return null;
                    }
                    i += 1;
                }
                return cur;
            },
            .choice => {
                let i: usize = 0;
                while (i < expr.children.len) {
                    if (next_pos := _.eval(expr.children[i], pos)) {
                        return next_pos;
                    }
                    i += 1;
                }
                return null;
            },
            .optional => {
                if (next_pos := _.eval(expr.child, pos)) {
                    return next_pos;
                }
                return pos;
            },
            .repeat => {
                let cur = pos;
                let count: usize = 0;
                while (true) {
                    if (max_r := expr.max_rep) {
                        if (count >= max_r) break;
                    }
                    if (next_pos := _.eval(expr.child, cur)) {
                        if (next_pos == cur) break;
                        cur = next_pos;
                        count += 1;
                    } else {
                        break;
                    }
                }
                if (count < expr.min_rep) return null;
                return cur;
            },
            .delimited => {
                let cur = pos;
                let count: usize = 0;
                if (first_pos := _.eval(expr.child, cur)) {
                    cur = first_pos;
                    count = 1;
                    while (true) {
                        if (max_r := expr.max_rep) {
                            if (count >= max_r) break;
                        }
                        if (after_delim := _.eval(expr.delim, cur)) {
                            if (after_item := _.eval(expr.child, after_delim)) {
                                cur = after_item;
                                count += 1;
                                continue;
                            }
                        }
                        break;
                    }
                }
                if (count < expr.min_rep) return null;
                return cur;
            },
            .pos_lookahead => {
                if (_.eval(expr.child, pos) != null) return pos;
                return null;
            },
            .neg_lookahead => {
                if (_.eval(expr.child, pos) == null) return pos;
                return null;
            },
            .quiet => {
                _.quiet_depth += 1;
                const res = _.eval(expr.child, pos);
                _.quiet_depth -= 1;
                return res;
            },
            .expected => {
                _.recordExpected(pos, expr.text);
                return null;
            },
        }
    }
}

pub fn computeLineCol(input: []const u8, offset: usize): LineCol {
    const clamped = if (offset > input.len) input.len else offset;
    let line: usize = 1;
    let col: usize = 1;
    let i: usize = 0;
    while (i < clamped) {
        if (input[i] == '\n') {
            line += 1;
            col = 1;
        } else {
            col += 1;
        }
        i += 1;
    }
    return LineCol.init(line, col, clamped);
}
