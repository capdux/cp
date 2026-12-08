// Type definitions for CP

import {  } from "../../peg-runtime/src/index.cp";
export class Grammar {
    allocator: std.mem.Allocator,
    exprs: std.ArrayListUnmanaged(Expr),
    rules: std.StringHashMapUnmanaged(usize),
    trace_enabled: bool,
    fn init(allocator: std.mem.Allocator): Grammar;
    fn deinit(_: auto);
    fn addExpr(_: auto, expr: Expr): !usize;
    fn literal(_: auto, text: &[]u8): !usize;
    fn charClass(_: auto, ranges: &[]CharRange, inverted: bool): !usize;
    fn anyChar(_: auto): !usize;
    fn eof(_: auto): !usize;
    fn ruleRef(_: auto, name: &[]u8): !usize;
    fn sequence(_: auto, children: &[]usize): !usize;
    fn choice(_: auto, children: &[]usize): !usize;
    fn optional(_: auto, child: usize): !usize;
    fn zeroOrMore(_: auto, child: usize): !usize;
    fn oneOrMore(_: auto, child: usize): !usize;
    fn repeatRange(_: auto, child: usize, min_rep: usize, max_rep: usize?): !usize;
    fn delimited(_: auto, item: usize, delim: usize, min_rep: usize, max_rep: usize?): !usize;
    fn posLookahead(_: auto, child: usize): !usize;
    fn negLookahead(_: auto, child: usize): !usize;
    fn quiet(_: auto, child: usize): !usize;
    fn expected(_: auto, label: &[]u8): !usize;
    fn defineRule(_: auto, name: &[]u8, expr_id: usize): !void;
    fn getRule(name: &[]u8): usize?;
    fn parseRule(rule_name: &[]u8, input: &[]u8, require_eof: bool): !ParseOutcome;
}

export class EvalState {
    grammar: &Grammar,
    input: &[]u8,
    farthest_pos: usize,
    expected_label: &[]u8,
    quiet_depth: usize,
    fn recordExpected(_: auto, pos: usize, label: &[]u8);
    fn eval(_: auto, expr_id: usize, pos: usize): usize?;
}

export fn computeLineCol(input: &[]u8, offset: usize): LineCol;
