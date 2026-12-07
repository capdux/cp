// cap/test/testPkgLeac.cp — Tests for leac package
import { test, expect } from "cap:test";
import {
    LeacError,
    Options,
    Position,
    PositionQuery,
    Token,
    LexerResult,
    RuleKind,
    Rule,
    Lexer,
    createLexer,
    createLexerWithOptions,
    escapeRegExp,
    matchStickyPattern,
} from "leac";

const std = @import("std");

test("leac: basic literal, string, regex, discard, and replacement rules", () => {
    const alloc = std.heap.page_allocator;
    const rules: [5]Rule = [
        Rule{ name: "ws", kind: RuleKind{ regex: "[ \t\n]+" }, discard: true },
        Rule.literal("+"),
        Rule.string("eq", "=="),
        Rule.replacement("num", "[0-9]+", "", "#$&"),
        Rule.regex("ident", "[a-zA-Z_][a-zA-Z0-9_]*", ""),
    ];

    const lexer = try createLexer(&rules, "main", Options{ line_numbers: true });
    let res = try lexer.lex(alloc, "foo + 42\n== bar", 0);
    defer res.deinit();

    expect(res.complete).toBe(true);
    expect(res.tokens.items.len == 5).toBe(true);

    expect(std.mem.eql(u8, res.tokens.items[0].name, "ident")).toBe(true);
    expect(std.mem.eql(u8, res.tokens.items[0].text, "foo")).toBe(true);
    expect(res.tokens.items[0].line == 1).toBe(true);
    expect(res.tokens.items[0].column == 1).toBe(true);

    expect(std.mem.eql(u8, res.tokens.items[1].name, "+")).toBe(true);
    expect(std.mem.eql(u8, res.tokens.items[2].name, "num")).toBe(true);
    expect(std.mem.eql(u8, res.tokens.items[2].text, "#42")).toBe(true);
    expect(res.tokens.items[2].len == 2).toBe(true);

    expect(std.mem.eql(u8, res.tokens.items[3].name, "eq")).toBe(true);
    expect(res.tokens.items[3].line == 2).toBe(true);
    expect(res.tokens.items[3].column == 1).toBe(true);

    expect(std.mem.eql(u8, res.tokens.items[4].text, "bar")).toBe(true);
    expect(std.mem.eql(u8, res.tokens.items[4].state, "main")).toBe(true);
});

test("leac: composable push/pop lexers and partial tokenization", () => {
    const alloc = std.heap.page_allocator;
    const str_rules: [2]Rule = [
        Rule{ name: "quote_end", kind: RuleKind{ exact_str: "\"" }, pop: true },
        Rule.regex("chars", "[^\"]+", ""),
    ];
    const str_lexer = try createLexer(&str_rules, "string", Options{});

    const root_rules: [3]Rule = [
        Rule{ name: "quote_start", kind: RuleKind{ exact_str: "\"" }, push: &str_lexer },
        Rule{ name: "ws", kind: RuleKind{ regex: " +" }, discard: true },
        Rule.regex("word", "[a-z]+", ""),
    ];
    const root_lexer = try createLexerWithOptions(&root_rules, Options{});

    let res = try root_lexer.lex(alloc, "say \"hello\" ok", 0);
    defer res.deinit();

    expect(res.complete).toBe(true);
    expect(res.tokens.items.len == 5).toBe(true);
    expect(std.mem.eql(u8, res.tokens.items[2].state, "string")).toBe(true);
    expect(std.mem.eql(u8, res.tokens.items[2].text, "hello")).toBe(true);
    expect(std.mem.eql(u8, res.tokens.items[4].text, "ok")).toBe(true);

    let partial = try root_lexer.lex(alloc, "say !!!", 0);
    defer partial.deinit();
    expect(partial.complete).toBe(false);
    expect(partial.offset == 4).toBe(true);
});

test("leac: validation errors and escapeRegExp", () => {
    const alloc = std.heap.page_allocator;
    const bad_name: [1]Rule = [Rule.literal("")];
    const err1 = createLexer(&bad_name, "", Options{});
    expect(err1 == LeacError.EmptyRuleName).toBe(true);

    const bad_global: [1]Rule = [Rule.regex("a", "a+", "g")];
    const err2 = createLexer(&bad_global, "", Options{});
    expect(err2 == LeacError.GlobalFlagNotAllowed).toBe(true);

    const esc = try escapeRegExp(alloc, "a.b*c?");
    defer alloc.free(esc);
    expect(std.mem.eql(u8, esc, "a\\.b\\*c\\?")).toBe(true);
    expect(matchStickyPattern("foo|bar", "barbaz", 0, false) == 3).toBe(true);
});
