import * as peg from "../../packages/peg/src/index.cp";
import { print } from "cap:io";

const std = @import("std");

pub fn main() !void {
    const alloc = std.heap.page_allocator;
    let g = peg.Grammar.init(alloc);
    defer g.deinit();

    // Grammar: list = "[" (number ** ",") "]" where number = ['0'..'9']+
    const digit_ranges: [1]peg.CharRange = .{ peg.CharRange.range('0', '9') };
    const digit = try g.charClass(&digit_ranges, false);
    const number = try g.oneOrMore(digit);
    try g.defineRule("number", number);

    const lbrack = try g.literal("[");
    const rbrack = try g.literal("]");
    const comma = try g.literal(",");
    const num_ref = try g.ruleRef("number");
    const items = try g.delimited(num_ref, comma, 0, null);
    const seq_children: [3]usize = .{ lbrack, items, rbrack };
    const list_rule = try g.sequence(&seq_children);
    try g.defineRule("list", list_rule);

    // 1. Valid list
    const ok1 = try g.parseRule("list", "[1,1,2,3,5,8]", true);
    if (!ok1.matched or ok1.end_pos != 13) return error.ListParseFailed;

    // 2. Empty list
    const ok2 = try g.parseRule("list", "[]", true);
    if (!ok2.matched or ok2.end_pos != 2) return error.EmptyListFailed;

    // 3. Invalid list (missing closing bracket)
    const bad = try g.parseRule("list", "[1,2", true);
    if (bad.matched) return error.ExpectedFailure;
    if (!std.mem.eql(u8, bad.expected_label, "]")) return error.ExpectedLabelMismatch;

    // 4. Prefix match when require_eof = false
    const pref = try g.parseRule("list", "[42]trailing", false);
    if (!pref.matched or !std.mem.eql(u8, pref.slice("[42]trailing"), "[42]")) return error.PrefixFailed;

    // 5. Lookahead + quiet + expected
    const ws_ranges: [2]peg.CharRange = .{ peg.CharRange.single(' '), peg.CharRange.single('\t') };
    const ws = try g.quiet(try g.oneOrMore(try g.charClass(&ws_ranges, false)));
    const exp_id = try g.expected("identifier");
    const choice_kids: [2]usize = .{ ws, exp_id };
    try g.defineRule("ws_or_err", try g.choice(&choice_kids));
    const err_res = try g.parseRule("ws_or_err", "x", true);
    if (err_res.matched or !std.mem.eql(u8, err_res.expected_label, "identifier")) return error.QuietExpectedMismatch;

    // 6. LineCol helper
    const lc = peg.computeLineCol("ab\ncde", 5);
    if (lc.line != 2 or lc.column != 3) return error.LineColMismatch;

    print("testPkgPeg: ALL PASSED\n");
}
