// Tests for moo (npm/moo@0.5.3)
const std = @import("std");
import { test, expect } from "cap:test";
import { strEq } from "cap:ascii";
import {
    MooError, Pattern, RuleSpec, StateSpec, KeywordEntry,
    compile, compileStates, keywords, errorRule, fallbackRule, includeState, reEscape, countCaptureGroups,
} from "moo";

fn stripQuotes(text: string): string {
    if (text.len >= 2) return text[1 .. text.len - 1];
    return text;
}

test("moo: stateless compile with fast single-char, literals, regex, keywords, and value transform", () => {
    const alloc = std.testing.allocator;
    const kw_if: [1]string = ["if"];
    const kw_else: [1]string = ["else"];
    const kw_entries: [2]KeywordEntry = [
        KeywordEntry{ type_name: "kw_if", words: &kw_if },
        KeywordEntry{ type_name: "kw_else", words: &kw_else },
    ];
    let kw_map = try keywords(alloc, &kw_entries);
    defer kw_map.deinit();

    const p_lparen: [1]Pattern = [Pattern{ .literal = "(" }];
    const p_rparen: [1]Pattern = [Pattern{ .literal = ")" }];
    const p_ws: [1]Pattern = [Pattern{ .regex = "[ \t]+" }];
    const p_nl: [1]Pattern = [Pattern{ .literal = "\n" }];
    const p_num: [1]Pattern = [Pattern{ .regex = "[0-9]+" }];
    const p_str: [1]Pattern = [Pattern{ .regex = "\"[^\"]*\"" }];
    const p_ident: [1]Pattern = [Pattern{ .regex = "[a-zA-Z_][a-zA-Z0-9_]*" }];

    const rules: [7]RuleSpec = [
        RuleSpec{ type_name: "lparen", match: &p_lparen },
        RuleSpec{ type_name: "rparen", match: &p_rparen },
        RuleSpec{ type_name: "ws", match: &p_ws },
        RuleSpec{ type_name: "nl", match: &p_nl, lineBreaks: true },
        RuleSpec{ type_name: "number", match: &p_num },
        RuleSpec{ type_name: "string", match: &p_str, value: stripQuotes },
        RuleSpec{ type_name: "ident", match: &p_ident, keywords: &kw_map },
    ];

    let lexer = try compile(alloc, &rules);
    defer lexer.deinit();
    try lexer.reset("if (x)\n\"hi\" 42", null);

    const t1 = (try lexer.next()).?;
    expect(strEq(t1.type, "kw_if")).toBe(true);
    expect(t1.line).toBe(1);
    expect(t1.col).toBe(1);

    const t2 = (try lexer.next()).?;
    expect(strEq(t2.type, "ws")).toBe(true);
    const t3 = (try lexer.next()).?;
    expect(strEq(t3.type, "lparen")).toBe(true);
    const t4 = (try lexer.next()).?;
    expect(strEq(t4.type, "ident")).toBe(true);
    expect(strEq(t4.value, "x")).toBe(true);
    const t5 = (try lexer.next()).?;
    expect(strEq(t5.type, "rparen")).toBe(true);
    const t6 = (try lexer.next()).?;
    expect(strEq(t6.type, "nl")).toBe(true);
    expect(t6.lineBreaks).toBe(1);
    const t7 = (try lexer.next()).?;
    expect(strEq(t7.type, "string")).toBe(true);
    expect(strEq(t7.value, "hi")).toBe(true);
    expect(t7.line).toBe(2);
    expect(t7.col).toBe(1);
    const t8 = (try lexer.next()).?;
    expect(strEq(t8.type, "ws")).toBe(true);
    const t9 = (try lexer.next()).?;
    expect(strEq(t9.type, "number")).toBe(true);
    expect(strEq(t9.value, "42")).toBe(true);
    expect((try lexer.next()) == null).toBe(true);
});

test("moo: stateful lexer with push, pop, include, $all, save/reset, and clone", () => {
    const alloc = std.testing.allocator;
    const p_open: [1]Pattern = [Pattern{ .literal = "{" }];
    const p_close: [1]Pattern = [Pattern{ .literal = "}" }];
    const p_word: [1]Pattern = [Pattern{ .regex = "[a-z]+" }];
    const p_ws: [1]Pattern = [Pattern{ .regex = "[ ]+" }];

    const main_rules: [2]RuleSpec = [
        RuleSpec{ type_name: "lbrace", match: &p_open, push: "inner" },
        RuleSpec{ type_name: "word", match: &p_word },
    ];
    const inner_rules: [2]RuleSpec = [
        RuleSpec{ type_name: "rbrace", match: &p_close, pop: 1 },
        includeState("main"),
    ];
    const all_rules: [1]RuleSpec = [
        RuleSpec{ type_name: "ws", match: &p_ws },
    ];

    const states: [3]StateSpec = [
        StateSpec{ name: "main", rules: &main_rules },
        StateSpec{ name: "inner", rules: &inner_rules },
        StateSpec{ name: "$all", rules: &all_rules },
    ];

    let lexer = try compileStates(alloc, &states, "main");
    defer lexer.deinit();
    try lexer.reset("a { b } c", null);

    expect(strEq((try lexer.next()).?.type, "word")).toBe(true);
    expect(strEq((try lexer.next()).?.type, "ws")).toBe(true);
    expect(strEq((try lexer.next()).?.type, "lbrace")).toBe(true);
    expect(strEq(lexer.currentState(), "inner")).toBe(true);

    let saved = try lexer.save(alloc);
    defer saved.deinit(alloc);

    expect(strEq((try lexer.next()).?.type, "ws")).toBe(true);
    expect(strEq((try lexer.next()).?.type, "word")).toBe(true);
    expect(strEq((try lexer.next()).?.type, "ws")).toBe(true);
    expect(strEq((try lexer.next()).?.type, "rbrace")).toBe(true);
    expect(strEq(lexer.currentState(), "main")).toBe(true);

    // Clone & restore from saved state
    let cloned = try lexer.clone(alloc);
    defer cloned.deinit();
    try cloned.reset(" b }", saved);
    expect(strEq(cloned.currentState(), "inner")).toBe(true);
    expect(strEq((try cloned.next()).?.type, "ws")).toBe(true);
    expect(strEq((try cloned.next()).?.value, "b")).toBe(true);
});

test("moo: fallback rule, error rule, formatError, and compile validation", () => {
    const alloc = std.testing.allocator;
    const p_num: [1]Pattern = [Pattern{ .regex = "[0-9]+" }];
    const fb_rules: [2]RuleSpec = [
        RuleSpec{ type_name: "num", match: &p_num },
        fallbackRule("text"),
    ];
    let fb_lexer = try compile(alloc, &fb_rules);
    defer fb_lexer.deinit();
    try fb_lexer.reset("abc123def", null);

    const f1 = (try fb_lexer.next()).?;
    expect(strEq(f1.type, "text")).toBe(true);
    expect(strEq(f1.value, "abc")).toBe(true);
    const f2 = (try fb_lexer.next()).?;
    expect(strEq(f2.type, "num")).toBe(true);
    expect(strEq(f2.value, "123")).toBe(true);
    const f3 = (try fb_lexer.next()).?;
    expect(strEq(f3.type, "text")).toBe(true);
    expect(strEq(f3.value, "def")).toBe(true);

    // Error rule + formatError
    const err_rules: [2]RuleSpec = [
        RuleSpec{ type_name: "num", match: &p_num },
        errorRule("bad"),
    ];
    let err_lexer = try compile(alloc, &err_rules);
    defer err_lexer.deinit();
    try err_lexer.reset("123???", null);
    * = try err_lexer.next();
    const bad = (try err_lexer.next()).?;
    expect(strEq(bad.type, "bad")).toBe(true);
    expect(strEq(bad.value, "???")).toBe(true);

    const formatted = try err_lexer.formatError(alloc, bad, "unexpected");
    defer alloc.free(formatted);
    expect(std.mem.indexOf(u8, formatted, "unexpected at line 1 col 4:") != null).toBe(true);
    expect(std.mem.indexOf(u8, formatted, "^") != null).toBe(true);

    // Validation checks
    const p_cap: [1]Pattern = [Pattern{ .regex = "(foo)" }];
    const cap_rules: [1]RuleSpec = [RuleSpec{ type_name: "x", match: &p_cap }];
    expect(compile(alloc, &cap_rules) == MooError.CaptureGroupNotAllowed).toBe(true);

    const p_empty: [1]Pattern = [Pattern{ .regex = "a*" }];
    const empty_rules: [1]RuleSpec = [RuleSpec{ type_name: "x", match: &p_empty }];
    expect(compile(alloc, &empty_rules) == MooError.EmptyMatchPattern).toBe(true);

    expect(countCaptureGroups("(?:a)(b)")).toBe(1);
    const esc = try reEscape(alloc, "a-b+c");
    defer alloc.free(esc);
    expect(strEq(esc, "a\\x2db\\+c")).toBe(true);
});
